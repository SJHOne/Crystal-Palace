# Builds the plugin on this computer, tests it, packs it in a zip, and puts that on GitHub as a draft release.
# Nobody can see a draft but the repository's owners, until someone presses Publish on its page. Its words are in Notes.md.
# -NoUpload stops once the zip is made. Needs pluginval in tools\pluginval, and for uploading the GitHub CLI (winget install GitHub.cli, then gh auth login).
param([switch] $NoUpload)
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot)

function Stop-Release ($why) { Write-Host "`n$why`nNo release has been made." -ForegroundColor Red; exit 1 }
function Invoke-Step ($what, [scriptblock] $step) { Write-Host "`n== $what" -ForegroundColor Cyan; & $step | Out-Host; if ($LASTEXITCODE -ne 0) { Stop-Release "$what failed." } }

$bin = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
$cmake = 'cmake'; $ctest = 'ctest'; if (Test-Path "$bin\cmake.exe") { $cmake = "$bin\cmake.exe"; $ctest = "$bin\ctest.exe" }
$gh = "$env:ProgramFiles\GitHub CLI\gh.exe"; if (-not (Test-Path $gh)) { $gh = 'gh' }
$pluginval = 'tools\pluginval\pluginval.exe'; if (-not (Test-Path $pluginval)) { Stop-Release "$pluginval is missing. It comes from github.com/Tracktion/pluginval/releases." }

$found = Select-String -Path CMakeLists.txt -Pattern '^project\(CrystalPalace VERSION ([0-9.]+)'
if (-not $found) { Stop-Release 'CMakeLists.txt does not give a version.' }
$version = $found.Matches[0].Groups[1].Value; $tag = "v$version"; $zip = "build\release\Crystal-Palace-$version-Windows-VST3.zip"
Write-Host "Crystal Palace $version"

# Everything that could stop the upload is looked at first.
if (-not $NoUpload) {
    if (-not (Get-Command $gh -ErrorAction SilentlyContinue)) { Stop-Release 'The GitHub CLI is missing: winget install GitHub.cli, then gh auth login.' }
    if (git status --porcelain) { Stop-Release 'There are changes that have not been committed. A release must match its source.' }
    git fetch --quiet --tags origin; if ($LASTEXITCODE -ne 0) { Stop-Release 'GitHub could not be reached.' }
    $commit = git rev-parse HEAD
    if ($commit -ne (git rev-parse origin/main)) { Stop-Release 'This is not the same as main on GitHub. Push first (or pull).' }
    $made = & $gh release list --limit 200 --json tagName --jq '.[].tagName'; if ($LASTEXITCODE -ne 0) { Stop-Release 'GitHub did not give its list of releases. Try gh auth login.' }
    if ($made -contains $tag -or (git tag --list $tag)) { Stop-Release "$tag has been made already. Give CMakeLists.txt a new version, commit it and push." }
}

$plugin = (Join-Path (Get-Location) 'build\full\CrystalPalace_artefacts\Release\VST3\Crystal Palace.vst3')
Invoke-Step 'Configure' { & $cmake -S . -B build/full -G 'Visual Studio 17 2022' -A x64 }
Invoke-Step 'Build' { & $cmake --build build/full --config Release --parallel -- /verbosity:minimal }
Invoke-Step 'Test' { & $ctest --test-dir build/full -C Release -j 2 --timeout 600 --output-on-failure }
Invoke-Step 'Pluginval, strictness 10' { $p = Start-Process $pluginval -ArgumentList '--strictness-level', '10', '--validate', "`"$plugin`"" -PassThru -Wait -WindowStyle Hidden; "pluginval ended with $($p.ExitCode)"; $global:LASTEXITCODE = $p.ExitCode }

Write-Host "`n== Pack" -ForegroundColor Cyan
$folder = 'build\release\Crystal Palace'
if (Test-Path $folder) { Remove-Item -Recurse -Force $folder }; if (Test-Path $zip) { Remove-Item -Force $zip }
New-Item -ItemType Directory -Force $folder | Out-Null
Copy-Item -Recurse $plugin $folder; Copy-Item 'release\Read me.txt' $folder; Copy-Item 'manual\Crystal Palace Manual.pdf' $folder; Copy-Item LICENSE "$folder\LICENSE.txt"; Copy-Item NOTICE "$folder\NOTICE.txt"
Compress-Archive -Path $folder -DestinationPath $zip
Write-Host "The zip is $((Get-Item $zip).FullName)" -ForegroundColor Green
if ($NoUpload) { exit 0 }

if ((git status --porcelain) -or (git rev-parse HEAD) -ne $commit) { Stop-Release 'The source changed during the build. Start again.' }
Invoke-Step 'Put a draft release on GitHub' { & $gh release create $tag $zip --draft --target $commit --title "Crystal Palace $version" --notes-file release/Notes.md }
Write-Host 'It is a draft. Look it over on GitHub, under Releases, and press Publish when it is ready.' -ForegroundColor Green
