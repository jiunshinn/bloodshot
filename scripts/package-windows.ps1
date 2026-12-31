# Use a Visual Studio developer terminal with Blood, Clang, CMake and Qt on PATH.
param([string]$BuildDir = "build")
$ErrorActionPreference = "Stop"
Set-Location (Join-Path $PSScriptRoot "..")
function Invoke-BloodshotCommand {
    param([string]$Program, [string[]]$Arguments)
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Program exited with code $LASTEXITCODE" }
}
if (-not $env:BLOOD_CPU) { $env:BLOOD_CPU = "generic" }
Invoke-BloodshotCommand "cmake" @("-S", ".", "-B", $BuildDir, "-DCMAKE_BUILD_TYPE=Release")
Invoke-BloodshotCommand "cmake" @("--build", $BuildDir, "--config", "Release", "--parallel")
New-Item -ItemType Directory -Path dist -Force | Out-Null
$tmp = Join-Path $PWD ("dist/stage-" + [guid]::NewGuid().ToString("N"))
$bundle = Join-Path $tmp "Bloodshot"
New-Item -ItemType Directory -Path "$bundle/licenses" -Force | Out-Null
try {
    Copy-Item "$BuildDir/bloodshot.exe", "$BuildDir/bloodshot_ui.dll" -Destination $bundle
    Copy-Item "packaging/START.txt" -Destination $bundle
    Copy-Item "assets/Inter-LICENSE.txt", "assets/icons/LICENSE" -Destination "$bundle/licenses"
    Copy-Item "packaging/notices/*" -Destination "$bundle/licenses"
    if (Get-Command "editbin" -ErrorAction SilentlyContinue) {
        Invoke-BloodshotCommand "editbin" @("/SUBSYSTEM:WINDOWS", "$bundle/bloodshot.exe")
    }
    # The Blood executable loads the Qt library at runtime.
    Invoke-BloodshotCommand "windeployqt" @("--release", "--no-translations", "--compiler-runtime", "--dir", $bundle, "$bundle/bloodshot_ui.dll")
    $test = Start-Process -FilePath "$bundle/bloodshot.exe" -ArgumentList "--sample --width 600 -o test.png" -WorkingDirectory $tmp -Wait -PassThru
    if ($test.ExitCode -ne 0 -or -not (Test-Path "$tmp/test.png")) { throw "The packaged export failed" }
    Compress-Archive -Path $bundle -DestinationPath "dist/Bloodshot-Windows-x64.zip" -Force
} finally {
    Remove-Item -LiteralPath $tmp -Recurse -Force
}
