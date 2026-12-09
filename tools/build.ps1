# Reproducible local build on Windows 11 (PowerShell). Starts with ONE native job for 8 GB RAM.
# Requires: JDK 17, Android SDK (NDK 27.2.12479018, CMake 3.22.1), Gradle 8.14.x on PATH.
param([int]$Jobs = 1)
Set-Location (Join-Path $PSScriptRoot "..")
git submodule update --init --recursive
$log = "build-resources.log"
$mon = Start-Job -ScriptBlock { param($p) while ($true) { $os = Get-CimInstance Win32_OperatingSystem; "{0} RAM_free_MB={1}" -f (Get-Date -Format T), [int]($os.FreePhysicalMemory/1024) | Add-Content $p; Start-Sleep 10 } } -ArgumentList (Join-Path (Get-Location) $log)
try { gradle --no-daemon assembleRelease "-Pnsc.ndkJobs=$Jobs" } finally { Stop-Job $mon; Remove-Job $mon }
Write-Host "APK: app\build\outputs\apk\release\app-release.apk"
