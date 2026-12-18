# The check for the Playlist dock sprints: builds Playlister from scratch, runs ctest (the UI test writes its
# pictures to screens\ next to this script), installs, and looks at the file formats of everything changed since
# the base commit.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File dock-kit\check.ps1
#
# Run it in the Playlister repo folder. It writes only build_x64, release (both ignored by git), screens\ in this
# kit and logs\ in this kit. Exit code 0 and "CHECK PASSED" mean everything passed.
param([string]$Base = '946a6f1')
$ErrorActionPreference = 'Continue'
if (-not (Test-Path 'CMakePresets.json') -or -not (Test-Path 'src\obs\playlister-source.c')) { 'Run this in the obs-playlister folder'; exit 2 }
$log = Join-Path $PSScriptRoot 'logs'
New-Item -ItemType Directory -Force $log | Out-Null
$screens = Join-Path $PSScriptRoot 'screens'
New-Item -ItemType Directory -Force $screens | Out-Null
$env:PL_DOCK_SCREENSHOTS = $screens
$problems = @()

# 1. The build, always from scratch: after a header change, an incremental build can keep old object files
# -U: a cache from an earlier configure keeps old option values (ENABLE_QT=OFF before Sprint 2). Not --fresh: that
# would also configure and build OBS in .deps again on every check (cmake/common/buildspec_common.cmake, _is_fresh)
cmake --preset windows-x64 -U ENABLE_FRONTEND_API -U ENABLE_QT > "$log\configure.log"
if ($LASTEXITCODE -ne 0) {
	Select-String -Path "$log\configure.log" -Pattern 'Error|error' | Select-Object -First 15 | ForEach-Object { $_.Line }
	"CHECK FAILED: cmake configure, see $log\configure.log"; exit 1
}
cmake --build --preset windows-x64 --config RelWithDebInfo --parallel --clean-first > "$log\build.log"
if ($LASTEXITCODE -ne 0) {
	Select-String -Path "$log\build.log" -Pattern 'error' | Select-Object -First 15 | ForEach-Object { $_.Line }
	"CHECK FAILED: the build, see $log\build.log"; exit 1
}
$warnings = @(Select-String -Path "$log\build.log" -Pattern 'warning (C|LNK)\d+' | ForEach-Object { $_.Line.Trim() } | Sort-Object -Unique)
if ($warnings) { $warnings; $problems += "$($warnings.Count) compiler warning(s)" }

# 2. ctest, with what failed run again alone up to 3 times
ctest --test-dir build_x64 -C RelWithDebInfo --output-on-failure --no-tests=error -j 8 > "$log\ctest.log"
$failed = $LASTEXITCODE -ne 0
Select-String -Path "$log\ctest.log" -Pattern 'tests passed|\*\*\*' | ForEach-Object { $_.Line.Trim() }
$againLog = "$log\ctest.log"
for ($try = 1; $failed -and $try -le 3; $try++) {
	"running what failed again, alone ($try of 3)"
	if ($try -gt 1) { Start-Sleep -Seconds 20 }
	$againLog = "$log\ctest-again.log"
	ctest --test-dir build_x64 -C RelWithDebInfo --output-on-failure --rerun-failed > $againLog
	$failed = $LASTEXITCODE -ne 0
	Select-String -Path $againLog -Pattern 'tests passed|\*\*\*' | ForEach-Object { $_.Line.Trim() }
}
if ($failed) {
	# test-fetch gives a localhost connection 5 s, and Windows needs 2 s of them to refuse ::1, so it can fail on a
	# busy PC. It counts only when the code it tests was changed.
	$others = @(Select-String -Path $againLog -Pattern '^\s*\d+ - (\S+) \(' | ForEach-Object { $_.Matches[0].Groups[1].Value } | Where-Object { $_ -ne 'test-fetch' })
	if ($others -or (git diff --name-only $Base -- src/providers tests/test-fetch.c)) { $problems += "ctest, see $againLog" }
	else { 'NOTE: only test-fetch fails, and nothing it tests was changed. Log it and go on.' }
}
$listed = @(ctest --test-dir build_x64 -C RelWithDebInfo -N | Select-String -Pattern 'Test +#\d+: (\S+)' | ForEach-Object { $_.Matches[0].Groups[1].Value })
"ctest knows $($listed.Count) tests; dock tests: $(($listed | Where-Object { $_ -like '*dock*' }) -join ', ')"

# 3. The plugin as OBS gets it
cmake --install build_x64 --config RelWithDebInfo --prefix release/RelWithDebInfo > "$log\install.log"
if ($LASTEXITCODE -ne 0) { "CHECK FAILED: cmake --install, see $log\install.log"; exit 1 }

# 4. File formats: line endings, byte order marks, empty files, JSON, clang-format 17.0.3, gersemi 0.21.0
$crlf = @(git ls-files --eol | Where-Object { $_ -like 'i/crlf*' }).Count
if ($crlf -ne 8) { $problems += "$crlf files are CRLF in git, 8 expected" }
$changed = @(@(git diff --name-only $Base) + @(git ls-files --others --exclude-standard) | Sort-Object -Unique | Where-Object { $_ -notlike 'dock-kit/*' -and $_ -ne '.gitignore' -and (Test-Path $_) })
foreach ($file in $changed) {
	$bytes = [IO.File]::ReadAllBytes((Resolve-Path $file).Path)
	if ($bytes.Length -eq 0) { $problems += "$file is empty" }
	if ($bytes.Length -ge 3 -and $bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB -and $bytes[2] -eq 0xBF) { $problems += "$file has a byte order mark" }
	if ($file -match '\.json$') {
		try { Get-Content -Raw -Encoding UTF8 $file | ConvertFrom-Json | Out-Null } catch { $problems += "$file is not valid JSON" }
	}
}
# the look borrows from a TV series; its names stay out of the code, the UI and the docs
$named = @($changed | Where-Object { $_ -notmatch '\.(png|ico|icns)$' } | Where-Object { Select-String -Path $_ -Pattern 'LCARS|Star ?Trek|Starfleet|Okuda' -Quiet })
if ($named) { $problems += "a series name is in: $($named -join ', ')" }
$code = @($changed | Where-Object { $_ -match '^(src|tests)/.*\.(c|h|cpp|hpp)$' })
$cmake = @($changed | Where-Object { $_ -match 'CMakeLists\.txt$|\.cmake$' })
if (-not (Get-Command uvx -ErrorAction SilentlyContinue)) { $problems += 'uvx is missing, so the formatters were not run' }
else {
	if ($code) {
		uvx --quiet --from clang-format==17.0.3 clang-format --dry-run -Werror $code
		if ($LASTEXITCODE -ne 0) { $problems += 'clang-format 17.0.3 (fix with: uvx --from clang-format==17.0.3 clang-format -i <files>)' }
	}
	if ($cmake) {
		uvx --quiet --from gersemi==0.21.0 gersemi --check $cmake
		if ($LASTEXITCODE -ne 0) { $problems += 'gersemi 0.21.0 (fix with: uvx --from gersemi==0.21.0 gersemi -i <files>)' }
	}
}
$pictures = @(Get-ChildItem $screens -Filter '*.png' -ErrorAction SilentlyContinue)
"pictures in ${screens}: $($pictures.Count)"

if ($problems) { "CHECK FAILED: $($problems -join '; ')"; exit 1 }
'CHECK PASSED'
exit 0
