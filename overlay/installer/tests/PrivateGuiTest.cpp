#include "InstallerCore.hpp"
#include <commctrl.h>
#include <iostream>
#include <fstream>
using namespace Setup;
namespace
{
 DWORD targetPid=0;HWND found=nullptr,progress=nullptr,header=nullptr,operationStatus=nullptr;
 void Check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
 BOOL CALLBACK Find(HWND window,LPARAM){DWORD pid=0;GetWindowThreadProcessId(window,&pid);wchar_t name[128];GetClassNameW(window,name,128);if(pid==targetPid&&wcscmp(name,L"KsmEnhancedVerticalSetup")==0)found=window;return TRUE;}
 BOOL CALLBACK Children(HWND window,LPARAM){wchar_t name[128],text[2048];GetClassNameW(window,name,128);GetWindowTextW(window,text,2048);if(wcscmp(name,PROGRESS_CLASSW)==0)progress=window;if(_wcsicmp(name,L"Edit")==0&&(GetWindowLongPtrW(window,GWL_STYLE)&ES_MULTILINE))operationStatus=window;if(wcscmp(name,L"Static")==0&&wcsstr(text,L"0.5.6-Beta6")&&wcsstr(text,L"2.3.0"))header=window;return TRUE;}
 std::wstring Text(HWND w){wchar_t text[4096]{};SendMessageW(w,WM_GETTEXT,4096,reinterpret_cast<LPARAM>(text));return text;}
 std::wstring Snapshot(HWND window)
 {
  std::wstring value=Text(window);
  EnumChildWindows(window,[](HWND child,LPARAM parameter)->BOOL
  {
   auto& text=*reinterpret_cast<std::wstring*>(parameter);
   text+=L"|"+std::to_wstring(GetDlgCtrlID(child))+L":"+Text(child)+L":"+std::to_wstring(IsWindowEnabled(child));return TRUE;
  },reinterpret_cast<LPARAM>(&value));
  return value;
 }
 void Settle(HWND window)
 {
  // Wait for the complete language/operation refresh, not only the first HWND
  // property that changed. A hidden desktop never receives normal screen paints.
  const auto until=GetTickCount64()+15000;std::wstring previous;int stable=0;
  while(GetTickCount64()<until)
  {
   DWORD_PTR result=0;Check(SendMessageTimeoutW(window,WM_NULL,0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,5000,&result)!=0,"GUI synchronization timeout");
   const auto current=Snapshot(window);stable=current==previous?stable+1:0;previous=current;
   if(stable>=4)
   {
    Check(RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_FRAME|RDW_ALLCHILDREN|RDW_UPDATENOW)!=0,"GUI redraw failed");
    EnumChildWindows(window,[](HWND child,LPARAM)->BOOL{RedrawWindow(child,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_FRAME|RDW_UPDATENOW);UpdateWindow(child);return TRUE;},0);
    GdiFlush();return;
   }
   Sleep(75);
  }
  throw std::runtime_error("GUI text did not stabilize");
 }
 void SelectLanguage(HWND window,int language)
 {
  SendMessageW(GetDlgItem(window,10),CB_SETCURSEL,language,0);SendMessageW(window,WM_COMMAND,MAKEWPARAM(10,CBN_SELCHANGE),0);Settle(window);EnumChildWindows(window,Children,0);
  const wchar_t* installed[]={L"Installed version:",L"インストール済み:",L"설치된 버전:",L"已安装版本：",L"已安裝版本："};
  Check(operationStatus&&Text(operationStatus).find(installed[language])==0,"Installed status language is stale");
 }
 void CaptureOnce(HWND window,const Path& path)
 {
  Settle(window);
  RECT r{};GetWindowRect(window,&r);const int width=r.right-r.left,height=r.bottom-r.top;
  HDC dc=GetDC(window),mem=CreateCompatibleDC(dc);HBITMAP bitmap=CreateCompatibleBitmap(dc,width,height);const auto previous=SelectObject(mem,bitmap);
  const int parentState=SaveDC(mem);Check(PrintWindow(window,mem,2)!=0,"PrintWindow failed");
  // Keep the cross-process destination alive until the window thread has returned
  // to its message loop and flushed its GDI batch before reading bitmap pixels.
  Sleep(100);SendMessageW(window,WM_NULL,0,0);Sleep(25);RestoreDC(mem,parentState);
  GdiFlush();
  SelectObject(mem,previous);
  BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=width;bi.bmiHeader.biHeight=-height;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
  Bytes pixels(size_t(width)*height*4);Check(GetDIBits(mem,bitmap,0,height,pixels.data(),&bi,DIB_RGB_COLORS)!=0,"GetDIBits failed");
  BITMAPFILEHEADER file{};file.bfType=0x4D42;file.bfOffBits=sizeof(file)+sizeof(BITMAPINFOHEADER);file.bfSize=DWORD(file.bfOffBits+pixels.size());
  std::ofstream output(path,std::ios::binary);output.write(reinterpret_cast<char*>(&file),sizeof(file));output.write(reinterpret_cast<char*>(&bi.bmiHeader),sizeof(bi.bmiHeader));output.write(reinterpret_cast<char*>(pixels.data()),pixels.size());
  output.flush();
  DeleteObject(bitmap);DeleteDC(mem);ReleaseDC(window,dc);
  // Check pixels from the actual WM_PRINT output. Do not treat correct HWND
  // values as proof that a completed progress bar or controls were rendered.
  auto pixel=[&](int x,int y,int channel){return pixels[(size_t(y)*width+x)*4+channel];};
  RECT bar{};GetWindowRect(progress,&bar);
  Json measurement{{"window",{r.left,r.top,r.right,r.bottom}},{"progress",{bar.left,bar.top,bar.right,bar.bottom}},{"samples",Json::array()}};
  for(int fraction:{1,5,9})
  {
   const int x=bar.left-r.left+(bar.right-bar.left)*fraction/10,y=(bar.top+bar.bottom)/2-r.top;
   measurement["samples"].push_back(Json{{"x",x},{"y",y},{"rgb",{pixel(x,y,2),pixel(x,y,1),pixel(x,y,0)}}});
  }
  Path measurePath=path;measurePath.replace_extension(L".capture.json");WriteJson(measurePath,measurement);
  for(int fraction:{1,5,9})
  {
   const int x=bar.left-r.left+(bar.right-bar.left)*fraction/10,y=(bar.top+bar.bottom)/2-r.top;
   Check(pixel(x,y,1)>70&&pixel(x,y,1)>pixel(x,y,0)+20&&pixel(x,y,1)>pixel(x,y,2)+20,"Completed progress bar missing from captured pixels");
  }
  for(int id:{11,12,13,14,15,16})
  {
   RECT control{};GetWindowRect(GetDlgItem(window,id),&control);int ink=0;
   for(int y=control.top-r.top+4;y<control.bottom-r.top-4;++y)for(int x=control.left-r.left+4;x<control.right-r.left-4;++x)
    if(pixel(x,y,0)<220&&pixel(x,y,1)<220&&pixel(x,y,2)<220)++ink;
   if(ink<=20)throw std::runtime_error("Control text missing from captured pixels: "+std::to_string(id));
  }

 }
 void Capture(HWND window,const Path& path)
 {
  int complete=0;std::string last;
  for(int attempt=0;attempt<24;++attempt)
  {
   Path evidence=path;evidence.replace_filename(path.stem().wstring()+L"-attempt-"+std::to_wstring(attempt)+L".bmp");
   try
   {
    CaptureOnce(window,evidence);
    if(++complete>=1){Check(CopyFileW(evidence.c_str(),path.c_str(),FALSE)!=0,"Capture copy failed");return;}
   }
   catch(const std::exception& error)
   {
    last=error.what();
    if(last.find("captured pixels")==std::string::npos)throw;
    complete=0;
   }
   Sleep(100);
  }
  throw std::runtime_error("Native capture did not produce a complete painted frame: "+last);
 }
 bool Complete(HWND window, bool installed)
 {
  EnumChildWindows(window,Children,0);
  return progress&&SendMessageW(progress,PBM_GETPOS,0,0)==100&&!(GetWindowLongPtrW(progress,GWL_STYLE)&PBS_MARQUEE)
   &&IsWindowEnabled(GetDlgItem(window,10))&&IsWindowEnabled(GetDlgItem(window,11))
   &&bool(IsWindowEnabled(GetDlgItem(window,13)))==installed&&bool(IsWindowEnabled(GetDlgItem(window,12)))==!installed;
 }
 void WaitComplete(HWND window,bool installed)
 {
  const auto until=GetTickCount64()+90000;while(GetTickCount64()<until){if(Complete(window,installed))return;Sleep(100);}throw std::runtime_error("GUI operation timeout");
 }
}
int wmain(int argc,wchar_t** argv)
{
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);
 if(argc!=4&&argc!=5&&argc!=6&&argc!=7)return 2;const bool single=argc>=6;const int selectedLanguage=single?_wtoi(argv[5]):0;const int selectedMode=argc==7?_wtoi(argv[6]):-1;const bool onlineCases=argc==5||argc==7;const Path setup=argv[1],app=argv[2],output=argv[3];std::filesystem::create_directories(output);
 PROCESS_INFORMATION pi{};HDESK desktop=nullptr;Json result;
 try
 {
  const auto name=L"KsmSetupPrivate-"+std::to_wstring(GetCurrentProcessId());desktop=CreateDesktopW(name.c_str(),nullptr,nullptr,0,GENERIC_ALL,nullptr);Check(desktop!=nullptr,"CreateDesktop failed");
  auto command=L"\""+setup.wstring()+L"\" --target \""+app.wstring()+L"\" --language "+std::to_wstring(selectedLanguage)+L" --gui-action install";
  STARTUPINFOW si{};si.cb=sizeof(si);std::wstring full=L"winsta0\\"+name;si.lpDesktop=full.data();
  Check(CreateProcessW(setup.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,app.c_str(),&si,&pi)!=0,"CreateProcess failed");targetPid=pi.dwProcessId;
  const auto until=GetTickCount64()+15000;while(!found&&GetTickCount64()<until){EnumDesktopWindows(desktop,Find,0);Sleep(100);}Check(found!=nullptr,"GUI missing");
  Check(SetWindowPos(found,nullptr,0,0,0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOZORDER)!=0,"Private GUI positioning failed");WaitComplete(found,true);
  Json languages=Json::array();
  for(int language=single?selectedLanguage:0;language<(single?selectedLanguage+1:5);++language)
  {
   if(!single)SelectLanguage(found,language);else{Settle(found);EnumChildWindows(found,Children,0);}
   Check(header!=nullptr,"Version/support label missing");Check(IsWindowVisible(GetDlgItem(found,14))&&IsWindowVisible(GetDlgItem(found,15)),"Online controls missing");
   RECT client{},bounds{};GetClientRect(found,&client);GetWindowRect(GetDlgItem(found,15),&bounds);MapWindowPoints(nullptr,found,reinterpret_cast<POINT*>(&bounds),2);Check(bounds.bottom<=client.bottom&&bounds.right<=client.right,"Online controls outside client");
   const auto file=output/(L"installer-language-"+std::to_wstring(language)+L".bmp");Capture(found,file);languages.push_back(Json{{"language",language},{"title",Utf8(Text(found))},{"versionLabel",Utf8(Text(header))},{"operationStatus",Utf8(Text(operationStatus))},{"checkButton",Utf8(Text(GetDlgItem(found,14)))},{"releaseButton",Utf8(Text(GetDlgItem(found,15)))},{"screenshot",Utf8(file.wstring())}});
  }
  Json onlineScreens=Json::array();
  if(onlineCases)for(int mode=single?selectedMode:0;mode<(single?selectedMode+1:3);++mode)
  {
   SendMessageW(found,WM_APP+9,mode,0);
   for(int language=single?selectedLanguage:0;language<(single?selectedLanguage+1:5);++language)
   {
    if(!single)SelectLanguage(found,language);else{Settle(found);EnumChildWindows(found,Children,0);}
    const auto status=GetDlgItem(found,16);const auto text=Text(status);
    Check(text.find(L"0.5.7-Beta7")!=std::wstring::npos,"Injected update notice missing");
    Check((text.find(L"2.4.0")!=std::wstring::npos)==(mode==1),"Required KSM must appear only for cross-game update");
    Check(IsWindowEnabled(GetDlgItem(found,15))&&!IsWindowEnabled(GetDlgItem(found,12))&&IsWindowEnabled(GetDlgItem(found,13)),"Online notice changed local installation eligibility");
    RECT bounds{};GetClientRect(status,&bounds);RECT measured{0,0,bounds.right,bounds.bottom};HDC dc=GetDC(status);
    const auto font=reinterpret_cast<HFONT>(SendMessageW(status,WM_GETFONT,0,0));const auto old=SelectObject(dc,font);
    DrawTextW(dc,text.c_str(),int(text.size()),&measured,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX);
    SelectObject(dc,old);ReleaseDC(status,dc);Check(measured.bottom<=bounds.bottom,"Localized update notice clipped");
    const auto file=output/(L"online-"+std::to_wstring(mode)+L"-language-"+std::to_wstring(language)+L".bmp");Capture(found,file);
    onlineScreens.push_back(Json{{"mode",mode},{"language",language},{"text",Utf8(text)},{"operationStatus",Utf8(Text(operationStatus))},{"screenshot",Utf8(file.wstring())}});
   }
  }
  SendMessageW(found,WM_COMMAND,13,0);WaitComplete(found,false);Settle(found);Check(std::filesystem::is_directory(app/L"skins"),"skins removed by GUI removal");Capture(found,output/L"installer-removal-complete.bmp");
  SendMessageW(found,WM_COMMAND,14,0);Check(!IsWindowEnabled(GetDlgItem(found,14)),"Online request did not start");
  PostMessageW(found,WM_CLOSE,0,0);Check(WaitForSingleObject(pi.hProcess,15000)==WAIT_OBJECT_0,"GUI did not close bounded online worker");
  result=Json{{"status","PASS"},{"languages",single?1:5},{"singleLanguageProcess",single},{"progressComplete",true},{"captureRepaintSynchronized",true},{"capturedProgressAndControlPixelsVerified",true},{"completeNativeFrame",true},{"captureMethod","Parent PrintWindow only; no child compositing; incomplete attempts preserved"},{"closedDuringOnlineCheck",true},{"privateDesktop",true},{"interactiveDesktopSwitched",false},{"globalInputInjected",false},{"screenshots",languages},{"setupSha256",FileHash(setup)},{"onlineNoticeCases",onlineScreens}};
 }
 catch(const std::exception& e){result=Json{{"status","FAIL"},{"error",e.what()}};if(found)PostMessageW(found,WM_CLOSE,0,0);if(pi.hProcess)WaitForSingleObject(pi.hProcess,15000);}
 if(pi.hThread)CloseHandle(pi.hThread);if(pi.hProcess)CloseHandle(pi.hProcess);if(desktop)CloseDesktop(desktop);
 WriteJson(output/L"result.json",result);std::cout<<result.dump(2);return result.at("status")=="PASS"?0:1;
}
