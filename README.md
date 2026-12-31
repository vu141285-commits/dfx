admin




$root = "C:\Users\Administrator\Downloads\dfx\fxsound-app-beta"
Set-Location $root

# 1. Chuan bi driver x64 Win10Signed + ptdevcon64.exe
New-Item -ItemType Directory -Force -Path "bin\x64\Drivers", "bin\x64\Factsoft", "installer_out" | Out-Null
Copy-Item "Installer\Drivers\Version13\Win10Signed\Driversx64\*" "bin\x64\Drivers\" -Force
Copy-Item "Installer\Apps\Version13\ptdevcon64.exe" "bin\x64\Drivers\ptdevcon64.exe" -Force
Copy-Item "Installer\Resources\Factsoft\*" "bin\x64\Factsoft\" -Recurse -Force

# 2. Tao thiet bi am thanh ao ngay tren may nay
Push-Location "bin\x64\Drivers"
.\ptdevcon64.exe install
Pop-Location
Start-Sleep -Seconds 3
Get-PnpDevice -Class MEDIA | Where-Object { $_.FriendlyName -match "FxSound|DFX" } | Format-Table Status, FriendlyName

# 3. Sua code de app nhan ca "DFX Audio Enhancer"
$sndFile = "audiopassthru\src\sndDevices\sndDevices_GetAll.cpp"
$sndText = Get-Content $sndFile -Raw
if (-not $sndText.Contains("if (!i_found_dfx_string)")) {
    $sndOld = "if (i_found_dfx_string)"
    $sndNew = "if (!i_found_dfx_string)`r`n`t`t`t`tpstrCalcLocationOfStrInStr_Wide(cast_handle->deviceFriendlyName[i], SND_DEVICES_DFX_PREVIOUS_DEVICE_STRING, 0, &i_found_start_location, &i_found_dfx_string);`r`n`t`t`tif (i_found_dfx_string)"
    $sndText = $sndText.Replace($sndOld, $sndNew)
    Set-Content $sndFile $sndText -Encoding UTF8 -NoNewline
}

$ctrlFile = "fxsound\Source\GUI\FxController.cpp"
$ctrlText = Get-Content $ctrlFile -Raw
$ctrlOld = 'else if (sound_device.deviceFriendlyName.find(L"FxSound Audio Enhancer") != std::wstring::npos)'
$ctrlNew = 'else if (sound_device.deviceFriendlyName.find(L"FxSound Audio Enhancer") != std::wstring::npos || sound_device.deviceFriendlyName.find(L"DFX Audio Enhancer") != std::wstring::npos)'
if ($ctrlText.Contains($ctrlOld)) {
    $ctrlText = $ctrlText.Replace($ctrlOld, $ctrlNew)
    Set-Content $ctrlFile $ctrlText -Encoding UTF8 -NoNewline
}

# 4. Cap nhat FxSound_Full_Setup.iss goi ptdevcon64.exe install dung thu muc
$iss = @'
[Setup]
AppName=FxSound Studio
AppVersion=1.0
AppPublisher=FxSound Custom
DefaultDirName={autopf}\FxSound LLC\FxSound
DefaultGroupName=FxSound
PrivilegesRequired=admin
OutputDir=installer_out
OutputBaseFilename=FxSound_Full_Setup
Compression=lzma2
SolidCompression=yes
ArchitecturesInstallIn64BitMode=x64compatible
CloseApplications=yes
UninstallDisplayIcon={app}\FxSound.exe

[Tasks]
Name: "desktopicon"; Description: "Tao bieu tuong FxSound ngoai Desktop"; Flags: unchecked
Name: "startup"; Description: "Tu dong chay cung Windows"; Flags: checkedonce

[Files]
Source: "bin\x64\FxSound.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "Installer\Resources\Factsoft\*"; DestDir: "{app}\Factsoft"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "bin\x64\Drivers\*"; DestDir: "{app}\Drivers"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\FxSound"; Filename: "{app}\FxSound.exe"; WorkingDir: "{app}"
Name: "{autodesktop}\FxSound"; Filename: "{app}\FxSound.exe"; WorkingDir: "{app}"; Tasks: desktopicon
Name: "{userstartup}\FxSound"; Filename: "{app}\FxSound.exe"; WorkingDir: "{app}"; Tasks: startup

[Run]
Filename: "{app}\Drivers\ptdevcon64.exe"; Parameters: "install"; WorkingDir: "{app}\Drivers"; StatusMsg: "Dang cai dat driver am thanh ao DFX..."; Flags: runhidden waituntilterminated
Filename: "{app}\FxSound.exe"; Description: "Mo FxSound ngay sau khi cai dat"; WorkingDir: "{app}"; Flags: nowait postinstall skipifsilent
'@
Set-Content "FxSound_Full_Setup.iss" $iss -Encoding UTF8

# 5. Rebuild FxSound.exe bang MSBuild
$msbuild = @(
    "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\MSBuild\Current\Bin\MSBuild.exe",
    "C:\Program Files\Microsoft Visual Studio\18\BuildTools\MSBuild\Current\Bin\MSBuild.exe"
) | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $msbuild -and (Test-Path "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe")) {
    $msbuild = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -requires Microsoft.Component.MSBuild -find "MSBuild\**\Bin\MSBuild.exe" | Select-Object -First 1
}
& $msbuild "fxsound\Project\FxSound.sln" /p:Configuration=Release /p:Platform=x64 /m

# 6. Dong goi lai installer_out\FxSound_Full_Setup.exe
$iscc = @(
    "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe",
    "$env:ProgramFiles\Inno Setup 6\ISCC.exe",
    "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe"
) | Where-Object { Test-Path $_ } | Select-Object -First 1
if ($iscc -and $LASTEXITCODE -eq 0) {
    & $iscc "FxSound_Full_Setup.iss"
    Write-Host "XONG: $root\installer_out\FxSound_Full_Setup.exe" -ForegroundColor Green
}
