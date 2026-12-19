@echo off
if exist XIIIMongooseFix.zip exit /b 1
7z a "XIIIMongooseFix.zip" "LICENSE" "LICENSE-Loader.txt" "README.md" "CHANGELOG.md" "docs\screenshots\*.png"
if errorlevel 1 exit /b 1
pushd data || exit /b 1
7z a "..\XIIIMongooseFix.zip" "system\dinput8.dll" "system\plugins\XIIIMongooseFix.asi" "system\plugins\XIIIMongooseFix.ini"
set result=%errorlevel%
popd
exit /b %result%
