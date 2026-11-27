@echo off
setlocal
set "dest=%~1"
if not defined dest set "dest=%~dp0bin\Release\shaders"
if not exist "%dest%" mkdir "%dest%"
if not exist "%VULKAN_SDK%\Bin\glslangValidator.exe" (
  echo Install the Vulkan SDK and set VULKAN_SDK.
  exit /b 1
)
for %%S in (raygen.rgen closesthit.rchit miss.rmiss shadow.rmiss water.comp display.comp) do (
  "%VULKAN_SDK%\Bin\glslangValidator.exe" --target-env vulkan1.2 -V "%~dp0shaders\%%S" -o "%dest%\%%S.spv"
  if errorlevel 1 exit /b 1
  "%VULKAN_SDK%\Bin\spirv-val.exe" --target-env vulkan1.2 "%dest%\%%S.spv"
  if errorlevel 1 exit /b 1
)
exit /b 0
