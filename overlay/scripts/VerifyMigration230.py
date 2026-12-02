"""SDK-free checks for the isolated 2.3.0 source trial, not gameplay/install validation."""
from pathlib import Path
import hashlib
import json
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
BASE = "5f654dd8f087adc3acdf326ce9b2158a073a3f7d"
PREVIOUS_BASE = "63d6546808fe3afad4469f3e4d12ca85145650d8"
KSON_BASE = "b13afaef8bb8011337f677b1573a112cd4f22ea1"
LEGACY_CONTRACT = "ksm-2.2.0-enhanced-skin-v1"


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def read(relative):
    return (ROOT / relative).read_text(encoding="utf-8-sig")


def git(*args, repo=ROOT):
    return subprocess.check_output(
        ["git", "-c", "safe.directory=" + repo.as_posix(), "-C", str(repo), *args]
    )


manifest = json.loads(read("patches/dependencies/manifest.json"))
require(manifest["upstreamCommit"] == BASE, "Dependency manifest must pin upstream 2.3.0")
require(git("cat-file", "-t", BASE).strip() == b"commit", "Pinned upstream object missing")
kson_tree = git("ls-tree", BASE, "kson").decode().split()
require(kson_tree[:3] == ["160000", "commit", KSON_BASE], "Unexpected native libkson revision")
require(git("rev-parse", "HEAD", repo=ROOT / "kson").decode().strip() == KSON_BASE,
        "Initialize the exact upstream 2.3.0 libkson submodule")
require(not git("diff", "--name-only", "HEAD", repo=ROOT / "kson").strip(),
        "The native libkson source must not contain unrecorded edits")

dependencies = []
for item in manifest["dependencies"]:
    repo = ROOT / item["path"]
    patch = ROOT / item["patch"]
    require(hashlib.sha256(patch.read_bytes()).hexdigest() == item["sha256"],
            "Dependency patch hash mismatch: " + item["patch"])
    actual = git("rev-parse", "HEAD", repo=repo).decode().strip()
    require(actual == item["baseCommit"], "Dependency base mismatch: " + item["path"])
    # A fresh checkout must apply the dependency patches before this check.
    # Reverse-check verifies the working source matches the recorded patch.
    git("apply", "--reverse", "--check", str(patch), repo=repo)
    dependencies.append({"path": item["path"], "baseCommit": actual, "patchSha256": item["sha256"]})

require('kAppVersion = U"v2.3.0"' in read("kshootmania/src/Common/CommonDefines.hpp"),
        "Game version must identify KSM 2.3.0")
require("K-Shoot Mania V2.3.0 - Enhanced Vertical Mod" in read("kshootmania/src/Main.cpp"),
        "Window title must identify KSM 2.3.0")
require(BASE in read("scripts/Build.ps1"), "Build metadata still points at an older upstream")

native_files = git("ls-tree", "-r", "--name-only", BASE).decode().splitlines()
native_source = [name for name in native_files if name.startswith("kshootmania/src/")]
missing = [name for name in native_source if not (ROOT / name).is_file()]
require(not missing, "Missing native source paths: " + repr(missing))

case = re.compile(r'TEST_CASE\s*\(\s*"([^"\n]+)"')
current_tests = set()
for path in (ROOT / "tests").glob("*.cpp"):
    current_tests.update(case.findall(path.read_text(encoding="utf-8-sig")))
native_tests = set()
for name in native_files:
    if name.startswith("tests/") and name.endswith(".cpp"):
        native_tests.update(case.findall(git("show", BASE + ":" + name).decode("utf-8-sig")))
require(bool(native_tests), "Native test discovery returned no cases")
require(native_tests <= current_tests, "Missing native test-case names: " + repr(sorted(native_tests - current_tests)))
for name in ("Camera", "Graphics", "Highway", "Records"):
    require((ROOT / ("tests/TestMigration230" + name + ".cpp")).is_file(), "Missing migration test source: " + name)

new_images = git("diff", "--diff-filter=A", "--name-only", PREVIOUS_BASE, BASE,
                 "--", "kshootmania/App/imgs/").decode().splitlines()
require(len(new_images) == 4, "Unexpected native 2.3.0 new-image set; review the pinned source")
assets = []
for name in new_images:
    original = git("show", BASE + ":" + name)
    require((ROOT / name).is_file(), "Missing native 2.3.0 image: " + name)
    current = (ROOT / name).read_bytes()
    require(current == original, "Native 2.3.0 base image differs: " + name)
    assets.append({"path": name, "sha256": hashlib.sha256(current).hexdigest()})

# This source trial deliberately leaves the existing installer on 2.2.0.
# Do not imply compatibility merely because the game now builds against 2.3.0.
profiles = json.loads(read("compatibility/targets.json"))["profiles"]
require(len(profiles) == 1 and profiles[0]["upstreamVersion"] == "2.2.0",
        "Installer support changed; require a separately reviewed 2.3.0 installer migration")
require(profiles[0]["runtimeContract"] == LEGACY_CONTRACT, "Unexpected legacy installer contract")
require(profiles[0]["sourceBaseCommit"] == PREVIOUS_BASE, "Unexpected legacy installer upstream")
require(profiles[0]["requiredFiles"] == [], "User-modifiable resources must not be hash-gated")
require(LEGACY_CONTRACT in read("installer/src/InstallerCore.cpp"), "Legacy installer boundary missing")
require("not a KSM 2.3.0 installer" in read("docs/MIGRATION_2.3.0.md"), "Document the installer limitation")

result = {
    "status": "PASS",
    "scope": "Static source contracts only; C++ builds, runtime, audio, performance, and installer validation are separate",
    "baseCommit": BASE,
    "ksonCommit": KSON_BASE,
    "nativeGameFilesRetained": len(native_source),
    "nativeTestCaseNamesRetained": len(native_tests),
    "testCaseNamesTotal": len(current_tests),
    "nativeNewAssets": assets,
    "dependencyPatches": dependencies,
    "installer": {"supportedKsmVersion": "2.2.0", "validFor230Trial": False, "runtimeContract": LEGACY_CONTRACT},
}
(ROOT / "build").mkdir(exist_ok=True)
(ROOT / "build/migration230-source-checks.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
print(json.dumps(result, indent=2))
