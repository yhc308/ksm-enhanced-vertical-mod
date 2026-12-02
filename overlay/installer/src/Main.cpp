#include "InstallerCore.hpp"
#include "UpdateCheck.hpp"
#include <mutex>
#include <commctrl.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <thread>
#include <memory>
#include <map>

namespace
{
	using namespace Setup;
	constexpr UINT kProgress = WM_APP + 1, kFinished = WM_APP + 2, kPercent = WM_APP + 3, kOnlineFinished = WM_APP + 4;
	std::unique_ptr<Package> g_package;
	HWND g_window{}, g_language{}, g_path{}, g_status{}, g_install{}, g_remove{}, g_browse{}, g_progress{}, g_hint{}, g_version{}, g_onlineStatus{}, g_checkOnline{}, g_releasePage{};
	HFONT g_font{};
	std::atomic_bool g_cancel{false};
	bool g_working = false, g_close = false;
	int g_lang = 1, g_percent = 0;
	std::thread g_onlineThread;
	std::atomic_bool g_onlineCancel{false};
	std::mutex g_onlineMutex;
	OnlineUpdate g_onlineResult;
	bool g_onlineBusy = false;
	Path g_target;
	std::string g_currentAction, g_installAction = "install";
	const wchar_t* T(const char* key)
	{
		static const std::map<std::string, std::vector<const wchar_t*>> text{
			{"title", {L"Enhanced Vertical Mod — Setup", L"Enhanced Vertical Mod — インストーラー", L"Enhanced Vertical Mod — 설치", L"Enhanced Vertical Mod — 安装程序", L"Enhanced Vertical Mod — 安裝程式"}},
			{"versionLabel", {L"Installer version: ", L"インストーラー: ", L"설치기 버전: ", L"安装程序版本：", L"安裝程式版本："}},
			{"baseLabel", {L"Supported KSM: ", L"対応KSM: ", L"지원 KSM: ", L"支持的KSM：", L"支援的KSM："}},
			{"checkOnline", {L"Check for updates", L"更新を確認", L"업데이트 확인", L"检查更新", L"檢查更新"}},
			{"openRelease", {L"Open release page", L"リリースページを開く", L"릴리즈 페이지 열기", L"打开发布页面", L"開啟發布頁面"}},
			{"onlineChecking", {L"Checking for updates...", L"更新を確認中…", L"업데이트 확인 중…", L"正在检查更新…", L"正在檢查更新…"}},
			{"onlineAvailable", {L"A compatible update is available: ", L"対応する更新があります: ", L"호환되는 새 업데이트가 있습니다: ", L"发现兼容更新：", L"有相容更新："}},
			{"onlineNewVersion", {L"A newer mod is available: ", L"新しいModがあります: ", L"새 모드 버전이 있습니다: ", L"有新版模组：", L"有新版模組："}},
			{"onlineNeedsGame", {L"Requires KSM ", L"対応KSM: ", L"필요한 KSM: ", L"需要KSM ", L"需要KSM "}},
			{"onlineReadRelease", {L". Read the release instructions first.", L"。先にリリースの移行手順をご確認ください。", L". 릴리즈의 이전 절차를 먼저 확인하세요.", L"。请先阅读发布说明中的迁移步骤。", L"。請先閱讀發布說明中的移轉步驟。"}},
			{"onlineNewContract", {L"Installation requirements changed. Read the release instructions first.", L"導入条件が変わりました。先にリリース案内をご確認ください。", L"설치 방식이 변경되었습니다. 릴리즈 안내를 먼저 확인하세요.", L"安装要求已改变，请先阅读发布说明。", L"安裝要求已變更，請先閱讀發布說明。"}},
			{"onlineCurrent", {L"This installer is up to date.", L"このインストーラーは最新です。", L"이 설치기는 최신 버전입니다.", L"此安装程序已是最新版本。", L"此安裝程式已是最新版本。"}},
			{"onlineUnknown", {L"No compatible release information is available.", L"対応するリリース情報がありません。", L"호환되는 릴리즈 정보를 확인할 수 없습니다.", L"未找到兼容的发布信息。", L"無法確認相容的發布資訊。"}},
			{"onlineUnavailable", {L"Unable to check for updates. Installation is still available.", L"更新を確認できません。インストールは可能です。", L"업데이트를 확인할 수 없습니다. 설치는 계속할 수 있습니다.", L"无法检查更新，仍可安装。", L"無法檢查更新，仍可安裝。"}},
			{"skinsDirectory", {L"Cannot prepare skins/: an existing file conflicts or access is denied. Details: ", L"skins/ を用意できません。ファイルの競合または権限を確認してください。詳細: ", L"skins/ 폴더를 준비할 수 없습니다. 같은 이름의 파일이나 접근 권한을 확인하세요. 상세: ", L"无法准备 skins/ 文件夹，请检查同名文件或权限。详情：", L"無法準備 skins/ 資料夾，請檢查同名檔案或權限。詳細："}},
			{"browse", {L"Choose folder", L"フォルダー選択", L"폴더 선택", L"选择文件夹", L"選擇資料夾"}},
			{"install", {L"Install mod", L"モードをインストール", L"모드 설치", L"安装模组", L"安裝模組"}},
			{"updateReady", {L"An update is available. Use Update mod.", L"更新できます。「モードを更新」を選択してください。", L"새 버전으로 업데이트할 수 있습니다. 모드 업데이트를 누르세요.", L"可以更新。请选择更新模组。", L"可以更新。請選擇更新模組。"}},
			{"sameVersion", {L"This build is already installed.", L"このビルドはインストール済みです。", L"이 빌드는 이미 설치되어 있습니다.", L"已安装此构建。", L"已安裝此組建。"}},
			{"downgrade", {L"A newer version is installed. Downgrading is not supported.", L"新しいバージョンがインストール済みです。ダウングレードには対応しません。", L"더 높은 버전이 설치되어 있어 다운그레이드할 수 없습니다.", L"已安装较新版本，不支持降级。", L"已安裝較新版本，不支援降級。"}},
			{"unsupportedUpdate", {L"No verified update path exists for this installation.", L"このインストールの対応する更新方法を確認できません。", L"이 설치본에서 지원되는 업데이트 경로를 확인할 수 없습니다.", L"此安装没有已验证的更新路径。", L"此安裝沒有已驗證的更新路徑。"}},
			{"updateButton", {L"Update mod", L"モードを更新", L"모드 업데이트", L"更新模组", L"更新模組"}},
			{"updateDone", {L"Update complete. Scores and settings preserved.", L"更新完了。スコアと設定は保持されました。", L"업데이트 완료. 점수와 설정을 보존했습니다.", L"更新完成。分数与设置已保留。", L"更新完成。分數與設定已保留。"}},
			{"remove", {L"Remove mod", L"モードを削除", L"모드 제거", L"移除模组", L"移除模組"}},
			{"select", {L"Choose the KSM 2.3.0 folder containing kshootmania.exe.", L"kshootmania.exe がある KSM 2.3.0 フォルダーを選択してください。", L"kshootmania.exe가 있는 KSM 2.3.0 폴더를 선택하세요.", L"请选择包含 kshootmania.exe 的 KSM 2.3.0 文件夹。", L"請選擇包含 kshootmania.exe 的 KSM 2.3.0 資料夾。"}},
			{"ready", {L"Compatible KSM 2.3.0 — ready to install", L"対応 KSM 2.3.0 — インストールできます", L"호환 KSM 2.3.0 — 설치 가능", L"兼容 KSM 2.3.0 — 可以安装", L"相容 KSM 2.3.0 — 可以安裝"}},
			{"installed", {L"Installed version: ", L"インストール済み: ", L"설치된 버전: ", L"已安装版本：", L"已安裝版本："}},
			{"working", {L"Working... Closing this window requests a safe rollback.", L"処理中… 閉じると安全に取り消します。", L"작업 중… 창을 닫으면 안전하게 취소·복구합니다.", L"处理中… 关闭窗口将安全取消并回滚。", L"處理中… 關閉視窗將安全取消並還原。"}},
			{"installDone", {L"Installation complete. Run ksm-enhanced-vertical.exe in the selected folder.", L"インストール完了。選択したフォルダーの ksm-enhanced-vertical.exe を起動してください。", L"설치 완료. 선택한 폴더의 ksm-enhanced-vertical.exe를 실행하세요.", L"安装完成。请运行所选文件夹中的 ksm-enhanced-vertical.exe。", L"安裝完成。請執行所選資料夾中的 ksm-enhanced-vertical.exe。"}},
			{"removeDone", {L"Mod removed. Scores and settings preserved. Edited images remain in place.", L"削除完了。スコアと設定は保存され、編集した画像はそのまま残ります。", L"모드 제거 완료. 점수·설정과 직접 수정한 이미지는 유지했습니다.", L"模组已移除。分数、设置及修改过的图片已保留。", L"模組已移除。分數、設定及修改過的圖片已保留。"}},
			{"hint", {L"You can still play the original K-Shoot Mania after installing the mod.\r\nRemoving the mod removes only mod files. EX scores, records and skin settings are preserved. Use this same setup EXE to remove it.", L"モードのインストール後も原版の K-Shoot Mania をプレイできます。\r\n削除時はモードファイルのみを削除し、EXスコア・記録・スキン設定などは保持します。削除にも同じインストーラーEXEを使用してください。", L"모드 설치 시에도 원본 K-Shoot Mania 플레이가 가능합니다.\r\n모드를 삭제 시, 모드 파일만 제거되며, 모드로 플레이했던 EX 스코어, 기록, 스킨 설정 파일 등은 보존됩니다. 제거 시에도 해당 설치기 EXE를 사용해주세요.", L"安装模组后，仍可游玩原版 K-Shoot Mania。\r\n移除时仅删除模组文件，保留使用模组时的 EX 分数、记录及皮肤设置等。移除时也请使用同一个安装程序 EXE。", L"安裝模組後，仍可遊玩原版 K-Shoot Mania。\r\n移除時僅刪除模組檔案，保留使用模組時的 EX 分數、記錄及外觀設定等。移除時也請使用同一個安裝程式 EXE。"}},
			{"cleanupWarning", {L"Operation completed, but some empty folders could not be cleaned up:", L"処理は完了しましたが、一部の空フォルダーを整理できませんでした:", L"작업은 완료됐지만 일부 빈 폴더를 정리하지 못했습니다:", L"操作已完成，但部分空文件夹无法清理：", L"操作已完成，但部分空資料夾無法清理："}},
			{"cleanupRecovered", {L"Recovered an interrupted mod removal.", L"中断されたモード削除を復旧しました。", L"중단된 모드 제거 작업을 복구했습니다.", L"已恢复中断的模组移除操作。", L"已恢復中斷的模組移除作業。"}},
			{"missingExe", {L"Cannot install because kshootmania.exe is missing from the selected folder. Details: ", L"選択したフォルダーに kshootmania.exe がないためインストールできません。詳細: ", L"선택된 경로에 kshootmania.exe가 없어 설치를 진행할 수 없습니다. 상세: ", L"所选路径中找不到 kshootmania.exe，无法继续安装。详情：", L"所選路徑中找不到 kshootmania.exe，無法繼續安裝。詳細："}},
			{"error", {L"Action stopped; files were preserved or rolled back. Details: ", L"処理を停止しました。ファイルは保持または復元されました。詳細: ", L"작업을 중단했습니다. 파일은 보존하거나 작업 전 상태로 복구했습니다. 상세: ", L"操作已停止，文件已保留或回滚。详情：", L"操作已停止，檔案已保留或還原。詳細："}},
			{"permission", {L"Write permission is required. Retry this action as administrator?", L"書き込み権限が必要です。管理者として再試行しますか？", L"쓰기 권한이 필요합니다. 관리자 권한으로 같은 작업을 재시도할까요?", L"需要写入权限。是否以管理员身份重试？", L"需要寫入權限。是否以管理員身分重試？"}},
			{"busy", {L"Close the game in this folder, then retry.", L"このフォルダーのゲームを終了してから再試行してください。", L"이 폴더에서 실행 중인 게임을 종료한 뒤 다시 시도하세요.", L"请关闭此文件夹中运行的游戏后重试。", L"請關閉此資料夾中執行的遊戲後重試。"}},
			{"target", {L"Unsupported original KSM executable or installation state. Details: ", L"原版KSM実行ファイルまたはインストール状態に対応していません。詳細: ", L"지원하지 않는 원본 KSM 실행 파일 또는 설치 상태입니다. 상세: ", L"原版KSM程序或安装状态不受支持。详情：", L"原版KSM程式或安裝狀態不受支援。詳細："}},
			{"runtimeMismatch", {L"This setup is for KSM 2.3.0 only. Remove a mod for KSM 2.2.0 or earlier using its original setup, then apply the official KSM 2.3.0 update before installing this mod.", L"このインストーラーはKSM 2.3.0専用です。KSM 2.2.0以前のモードを元のインストーラーで削除し、公式KSM 2.3.0へ更新してから導入してください。", L"KSM 2.3.0 전용 설치기입니다. KSM 2.2.0 이하 모드를 기존 설치기로 제거하고 공식 KSM 2.3.0 업데이트 후 설치하세요.", L"此安装程序仅适用于KSM 2.3.0。请用原安装程序移除KSM 2.2.0或更早版本的模组，再更新至官方KSM 2.3.0后安装。", L"此安裝程式僅適用於KSM 2.3.0。請用原安裝程式移除KSM 2.2.0或更早版本的模組，再更新至官方KSM 2.3.0後安裝。"}},
			{"dependency", {L"Required audio DLL is missing or incompatible. Details: ", L"必要な音声DLLがないか、互換性がありません。詳細: ", L"필수 오디오 DLL이 없거나 호환되지 않습니다. 상세: ", L"必需的音频DLL缺失或不兼容。详情：", L"必要的音訊DLL遺失或不相容。詳細："}},
			{"recovery", {L"Recovery files: ", L"復元用ファイル: ", L"복구 자료: ", L"恢复文件：", L"還原資料："}},
			{"kept", {L"Preserved edited/deleted image paths: ", L"維持した編集・削除画像: ", L"유지한 수정·삭제 이미지: ", L"保留的修改或删除图片：", L"保留的修改或刪除圖片："}}
		};
		return text.at(key).at(g_lang);
	}
	void Text(HWND control, const std::wstring& value) { SetWindowTextW(control, value.c_str()); }
	void RefreshOnline()
	{
		Text(g_checkOnline, T("checkOnline")); Text(g_releasePage, T("openRelease"));
		EnableWindow(g_checkOnline, !g_onlineBusy);
		std::lock_guard<std::mutex> lock(g_onlineMutex);
		const auto& r = g_onlineResult;
		std::wstring available = std::wstring(T("onlineAvailable")) + Wide(r.version) + L"\r\n" + Wide(r.revision);
		if (r.requiresGameMigration)
		{
			available = std::wstring(T("onlineNewVersion")) + Wide(r.version) + L"\r\n";
			available += r.supportedGame == "2.3.0" ? std::wstring(T("onlineNewContract")) : std::wstring(T("onlineNeedsGame")) + Wide(r.supportedGame) + T("onlineReadRelease");
		}
		Text(g_onlineStatus, g_onlineBusy ? std::wstring(T("onlineChecking")) :
			r.status == "available" ? available :
			std::wstring(T(r.status == "current" ? "onlineCurrent" : r.status == "unknown" ? "onlineUnknown" : "onlineUnavailable")));
		EnableWindow(g_releasePage, !g_onlineBusy && r.status == "available" && IsReleasePage(r.releaseUrl));
	}
	void StopOnline()
	{
		g_onlineCancel = true;
		if (g_onlineThread.joinable()) g_onlineThread.join();
		g_onlineBusy = false;
	}
	void BeginOnline()
	{
		if (g_onlineBusy) return;
		if (g_onlineThread.joinable()) g_onlineThread.join();
		g_onlineCancel = false; g_onlineBusy = true; RefreshOnline();
		const auto current = g_package->index;
		g_onlineThread = std::thread([current]
		{
			auto result = CheckOnlineUpdate(current, g_onlineCancel);
			{ std::lock_guard<std::mutex> lock(g_onlineMutex); g_onlineResult = std::move(result); }
			PostMessageW(g_window, kOnlineFinished, 0, 0);
		});
	}
	void SetProgress(int percent, int state = PBST_NORMAL)
	{
		g_percent = percent;
		SendMessageW(g_progress, PBM_SETMARQUEE, FALSE, 0);
		SetWindowLongPtrW(g_progress, GWL_STYLE, GetWindowLongPtrW(g_progress, GWL_STYLE) & ~PBS_MARQUEE);
		SendMessageW(g_progress, PBM_SETRANGE32, 0, 100);
		SendMessageW(g_progress, PBM_SETSTATE, state, 0);
		SendMessageW(g_progress, PBM_SETPOS, percent, 0);
		InvalidateRect(g_progress, nullptr, TRUE);
	}

	std::wstring ErrorText(const Json& result)
	{
		const auto code = result.value("code", "error");
		if (code == "missing_executable") return std::wstring(T("missingExe")) + Wide(result.value("message", ""));
		if (code == "runtime_mismatch") return T("runtimeMismatch");
		if (code == "skins_directory") return std::wstring(T("skinsDirectory")) + Wide(result.value("message", ""));
		if (code == "busy") return T("busy");
		if (code == "target") return std::wstring(T("target")) + Wide(result.value("message", ""));
		if (code.rfind("dependency_", 0) == 0) return std::wstring(T("dependency")) + Wide(result.value("message", ""));
		return std::wstring(T("error")) + Wide(result.value("message", "Unknown error"));
	}
	std::wstring CleanupNotice(std::wstring text, const Json& result)
	{
		if (result.contains("cleanupWarnings") && !result.at("cleanupWarnings").empty())
		{
			text += L"\r\n" + std::wstring(T("cleanupWarning"));
			for (const auto& warning : result.at("cleanupWarnings")) text += L"\r\n" + Wide(warning.at("path")) + L" (" + Wide(warning.at("reason")) + L")";
		}
		return text;
	}
	void SaveGuiReport(const Json& result)
	{
		wchar_t temp[32768];
		if (GetTempPathW(32768, temp)) try { auto report = result; report["installerVersion"] = g_package->index.at("version"); report["installerRevision"] = g_package->index.at("installerRevision"); report["installerRevisionNumber"] = g_package->index.value("installerRevisionNumber", 0); WriteJson(Path(temp) / L"KsmEnhancedVerticalSetup-last-result.json", report); } catch (...) {}
	}
	void Refresh()
	{
		SetWindowTextW(g_window, T("title")); Text(g_browse, T("browse")); Text(g_install, T("install")); Text(g_remove, T("remove")); Text(g_hint, T("hint"));
		Text(g_version, std::wstring(T("versionLabel")) + Wide(g_package->index.at("version")) + L"\r\n" + T("baseLabel") + L"2.3.0");
		RefreshOnline();
		EnableWindow(g_browse, !g_working); EnableWindow(g_language, !g_working);
		EnableWindow(g_install, FALSE); EnableWindow(g_remove, FALSE);
		if (g_working) { Text(g_status, T("working")); return; }
		if (g_target.empty()) { Text(g_status, T("select")); return; }
		Text(g_path, g_target.wstring());
		try
		{
			Engine engine(*g_package, g_target); const auto state = engine.Run("inspect");
			auto status = state.at("installed").get<bool>() ? std::wstring(T("installed")) + Wide(state.at("version")) : std::wstring(T("ready"));
			const bool updateAvailable = state.value("updateAvailable", false);
			g_installAction = updateAvailable ? "update" : "install";
			Text(g_install, T(updateAvailable ? "updateButton" : "install"));
			if (updateAvailable) status += L"\r\n" + std::wstring(T("updateReady"));
			else if (state.at("installed").get<bool>())
			{
				const auto reason = state.value("updateBlockedReason", "");
				status += L"\r\n" + std::wstring(T(reason.find("already") != std::string::npos ? "sameVersion" : reason.find("Downgrading") != std::string::npos ? "downgrade" : "unsupportedUpdate"));
			}
			if (state.value("cleanupRecovered", false)) { status = T("cleanupRecovered"); SaveGuiReport(state); }
			Text(g_status, CleanupNotice(status, state));
			EnableWindow(g_install, !state.at("installed").get<bool>() || state.value("updateAvailable", false)); EnableWindow(g_remove, state.at("installed").get<bool>());
		}
		catch (const Error& e) { const Json result{{"status", "FAIL"}, {"action", "inspect"}, {"target", Utf8(g_target.wstring())}, {"code", e.code}, {"message", e.what()}, {"systemCode", e.systemCode}}; Text(g_status, ErrorText(result)); SaveGuiReport(result); }
		catch (const std::exception& e) { const Json result{{"status", "FAIL"}, {"action", "inspect"}, {"target", Utf8(g_target.wstring())}, {"code", "invalid_data"}, {"message", e.what()}}; Text(g_status, ErrorText(result)); SaveGuiReport(result); }
	}
	void Choose()
	{
		const Path previous = g_target;
		IFileDialog* dialog = nullptr;
		if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))))
		{
			DWORD flags = 0; dialog->GetOptions(&flags); dialog->SetOptions(flags | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
			dialog->SetTitle(T("select"));
			if (SUCCEEDED(dialog->Show(g_window)))
			{
				IShellItem* item = nullptr;
				if (SUCCEEDED(dialog->GetResult(&item)))
				{
					PWSTR value = nullptr;
					if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &value))) { g_target = value; CoTaskMemFree(value); }
					item->Release();
				}
			}
			dialog->Release();
		}
		if (previous != g_target) SetProgress(0);
		Refresh();
	}
	Json WithSetupInfo(Json result)
	{
		result["installerVersion"] = g_package->index.at("version");
		result["installerRevision"] = g_package->index.at("installerRevision");
		result["installerRevisionNumber"] = g_package->index.value("installerRevisionNumber", 0);
		return result;
	}
	Json Execute(const std::string& action, const Path& target, std::function<void(const std::wstring&)> progress = {}, std::atomic_bool* cancel = nullptr, std::function<void(int)> progressValue = {})
	{
		try { Engine engine(*g_package, target); engine.progress = std::move(progress); engine.cancel = cancel; engine.progressValue = std::move(progressValue); return WithSetupInfo(engine.Run(action)); }
		catch (const Error& e) { return WithSetupInfo(Json{{"status", "FAIL"}, {"action", action}, {"code", e.code}, {"message", e.what()}, {"systemCode", e.systemCode}}); }
		catch (const std::exception& e) { return WithSetupInfo(Json{{"status", "FAIL"}, {"action", action}, {"code", "invalid_data"}, {"message", e.what()}}); }
	}
	void Start(const std::string& action)
	{
		if (g_working || g_target.empty()) return;
		g_working = true; g_cancel = false; g_currentAction = action; Refresh();
		SetProgress(0);
		SetWindowLongPtrW(g_progress, GWL_STYLE, GetWindowLongPtrW(g_progress, GWL_STYLE) | PBS_MARQUEE);
		SendMessageW(g_progress, PBM_SETMARQUEE, TRUE, 40);
		const Path target = g_target;
		std::thread([action, target]
		{
			auto result = Execute(action, target, [](const std::wstring& message) { PostMessageW(g_window, kProgress, 0, reinterpret_cast<LPARAM>(new std::wstring(message))); }, &g_cancel, [](int percent) { PostMessageW(g_window, kPercent, percent, 0); });
			PostMessageW(g_window, kFinished, 0, reinterpret_cast<LPARAM>(new Json(std::move(result))));
		}).detach();
	}
	LRESULT CALLBACK Procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
	{
		if (message == WM_COMMAND)
		{
			const int id = LOWORD(wparam);
			if (id == 10 && HIWORD(wparam) == CBN_SELCHANGE) { g_lang = int(SendMessageW(g_language, CB_GETCURSEL, 0, 0)); Refresh(); }
			if (id == 11) Choose();
			if (id == 12) Start(g_installAction);
			if (id == 13) Start("remove");
			if (id == 14) BeginOnline();
			if (id == 15) { std::lock_guard<std::mutex> lock(g_onlineMutex); if (!g_onlineBusy && g_onlineResult.status == "available" && IsReleasePage(g_onlineResult.releaseUrl)) ShellExecuteW(window, L"open", Wide(g_onlineResult.releaseUrl).c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
			return 0;
		}
#ifdef KSM_INSTALLER_TEST
		if (message == WM_APP + 9 && g_package->index.value("fixture", false) && wparam <= 2)
		{
			StopOnline();
			{
				std::lock_guard<std::mutex> lock(g_onlineMutex);
				g_onlineResult.status = "available";
				g_onlineResult.version = "0.5.7-Beta7";
				g_onlineResult.revision = "fixture-revision";
				g_onlineResult.supportedGame = wparam == 1 ? "2.4.0" : "2.3.0";
				g_onlineResult.requiresGameMigration = wparam != 0;
				g_onlineResult.releaseUrl = "https://github.com/yhc308/ksm-enhanced-vertical-mod/releases/tag/fixture";
				g_onlineResult.detail = "KSM_SETUP_GUI_ONLINE_FIXTURE";
			}
			RefreshOnline();
			return 0;
		}
#endif
		if (message == kOnlineFinished) { if (g_onlineThread.joinable()) g_onlineThread.join(); g_onlineBusy = false; RefreshOnline(); return 0; }
		if (message == kPercent) { SetProgress(int(wparam)); return 0; }
		if (message == kProgress)
		{
			std::unique_ptr<std::wstring> text(reinterpret_cast<std::wstring*>(lparam)); Text(g_status, std::wstring(T("working")) + L"\r\n" + *text); return 0;
		}
		if (message == kFinished)
		{
			std::unique_ptr<Json> result(reinterpret_cast<Json*>(lparam));
			g_working = false;
			SetProgress((*result)["status"] == "PASS" ? 100 : g_percent, result->value("code", "") == "cancelled" ? PBST_PAUSED : ((*result)["status"] == "PASS" ? PBST_NORMAL : PBST_ERROR));
			Refresh();
			if (result->value("code", "") == "permission" && !g_close)
			{
				if (MessageBoxW(window, T("permission"), T("title"), MB_YESNO | MB_ICONQUESTION) == IDYES)
				{
					const std::wstring params = L"--target \"" + g_target.wstring() + L"\" --language " + std::to_wstring(g_lang) + L" --gui-action " + Wide(g_currentAction);
					SHELLEXECUTEINFOW info{sizeof(info)}; info.lpVerb = L"runas"; const auto executable = ModulePath().wstring(); info.lpFile = executable.c_str(); info.lpParameters = params.c_str(); info.nShow = SW_SHOWNORMAL;
					if (ShellExecuteExW(&info)) { DestroyWindow(window); return 0; }
				}
			}
			std::wstring text;
			if ((*result)["status"] == "PASS")
			{
				text = T(g_currentAction == "install" ? "installDone" : g_currentAction == "update" ? "updateDone" : "removeDone");
				if (result->contains("recoveryDirectory") && !(*result)["recoveryDirectory"].get<std::string>().empty()) text += L"\r\n" + std::wstring(T("recovery")) + (g_target / Wide((*result)["recoveryDirectory"])).wstring();
				if (result->contains("preservedImages")) for (const auto& path : (*result)["preservedImages"]) text += L"\r\n" + std::wstring(T("kept")) + Wide(path);
			}
			else text = ErrorText(*result);
			Text(g_status, CleanupNotice(text, *result));
			SaveGuiReport(*result);
			if (g_close) DestroyWindow(window);
			return 0;
		}
		if (message == WM_CLOSE)
		{
			if (g_working) { g_cancel = true; g_close = true; return 0; }
			DestroyWindow(window); return 0;
		}
		if (message == WM_DESTROY) { StopOnline(); PostQuitMessage(0); return 0; }
		return DefWindowProcW(window, message, wparam, lparam);
	}
	void Control(const wchar_t* type, const wchar_t* text, DWORD style, int x, int y, int width, int height, int id, HWND& out)
	{
		out = CreateWindowExW(0, type, text, WS_CHILD | WS_VISIBLE | style, x, y, width, height, g_window, reinterpret_cast<HMENU>(INT_PTR(id)), GetModuleHandleW(nullptr), nullptr);
		SendMessageW(out, WM_SETFONT, reinterpret_cast<WPARAM>(g_font), TRUE);
	}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show)
{
	using namespace Setup;
	Path report; std::string action, guiAction; bool quiet = false;
	try
	{
		int argc = 0; LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
		for (int i = 1; i < argc; ++i)
		{
			const std::wstring arg = argv[i];
			if (arg == L"--quiet") quiet = true;
			else if (arg == L"--action" && i + 1 < argc) action = Utf8(argv[++i]);
			else if (arg == L"--gui-action" && i + 1 < argc) guiAction = Utf8(argv[++i]);
			else if (arg == L"--target" && i + 1 < argc) g_target = argv[++i];
			else if (arg == L"--report" && i + 1 < argc) report = argv[++i];
			else if (arg == L"--language" && i + 1 < argc) g_lang = _wtoi(argv[++i]);
			else throw Error("arguments", "Unknown or incomplete argument");
		}
		LocalFree(argv);
		if (g_lang < 0 || g_lang > 4) throw Error("arguments", "Invalid language index");
		const auto executable = ModulePath(); g_package = std::make_unique<Package>(executable);
		if (g_target.empty() && std::filesystem::exists(executable.parent_path() / L"kshootmania.exe")) g_target = executable.parent_path();
		if (!action.empty() || quiet)
		{
			if (action.empty()) throw Error("arguments", "--action is required with --quiet");
			if (g_target.empty()) throw Error("arguments", "--target is required outside the KSM folder");
			const auto result = Execute(action, g_target);
			if (!report.empty()) WriteJson(std::filesystem::absolute(report), result);
			return result.at("status") == "PASS" ? 0 : 2;
		}
		SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);
		CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
		INITCOMMONCONTROLSEX common{sizeof(common), ICC_PROGRESS_CLASS}; InitCommonControlsEx(&common);
		WNDCLASSW type{}; type.lpfnWndProc = Procedure; type.hInstance = instance; type.hIcon = reinterpret_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(101), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE | LR_SHARED)); type.hCursor = LoadCursorW(nullptr, IDC_ARROW); type.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1); type.lpszClassName = L"KsmEnhancedVerticalSetup"; RegisterClassW(&type);
		g_window = CreateWindowExW(0, type.lpszClassName, T("title"), WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, CW_USEDEFAULT, CW_USEDEFAULT, 800, 610, nullptr, nullptr, instance, nullptr);
		SendMessageW(g_window, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(LoadImageW(instance, MAKEINTRESOURCEW(101), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED)));
		g_font = CreateFontW(-17, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
		Control(WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_TABSTOP, 588, 20, 175, 200, 10, g_language);
		for (const auto* value : {L"EN — English", L"JP — 日本語", L"KR — 한국어", L"SC — 简体中文", L"TC — 繁體中文"}) SendMessageW(g_language, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(value));
		SendMessageW(g_language, CB_SETCURSEL, g_lang, 0);
		Control(L"STATIC", L"", SS_LEFT, 24, 18, 555, 52, 0, g_version);
		Control(L"EDIT", L"", ES_READONLY | ES_AUTOHSCROLL | WS_BORDER, 24, 85, 558, 29, 0, g_path);
		Control(L"BUTTON", T("browse"), BS_PUSHBUTTON | WS_TABSTOP, 595, 83, 167, 32, 11, g_browse);
		Control(L"EDIT", L"", ES_READONLY | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL, 24, 130, 738, 118, 0, g_status);
		Control(PROGRESS_CLASSW, L"", PBS_MARQUEE, 24, 255, 738, 16, 0, g_progress);
		Control(L"STATIC", T("hint"), SS_LEFT, 24, 285, 738, 78, 0, g_hint);
		Control(L"BUTTON", T("install"), BS_PUSHBUTTON | WS_TABSTOP, 365, 374, 190, 43, 12, g_install);
		Control(L"BUTTON", T("remove"), BS_PUSHBUTTON | WS_TABSTOP, 572, 374, 190, 43, 13, g_remove);
		Control(L"STATIC", L"", SS_LEFT, 24, 435, 460, 78, 16, g_onlineStatus);
		Control(L"BUTTON", T("checkOnline"), BS_PUSHBUTTON | WS_TABSTOP, 500, 435, 262, 32, 14, g_checkOnline);
		Control(L"BUTTON", T("openRelease"), BS_PUSHBUTTON | WS_TABSTOP, 500, 475, 262, 32, 15, g_releasePage);
		Refresh(); ShowWindow(g_window, show); UpdateWindow(g_window);
		BeginOnline();
		if (g_target.empty()) Choose();
		if (!guiAction.empty() && !g_target.empty()) Start(guiAction);
		MSG message{};
		while (GetMessageW(&message, nullptr, 0, 0) > 0) if (!IsDialogMessageW(g_window, &message)) { TranslateMessage(&message); DispatchMessageW(&message); }
		DeleteObject(g_font); CoUninitialize(); return 0;
	}
	catch (const std::exception& e)
	{
		Json result{{"status", "FAIL"}, {"code", "startup"}, {"message", e.what()}};
		if (!report.empty()) try { WriteJson(std::filesystem::absolute(report), result); } catch (...) {}
		if (!quiet) MessageBoxW(nullptr, Wide(e.what()).c_str(), L"KSM Enhanced Vertical Setup", MB_ICONERROR);
		return 2;
	}
}
