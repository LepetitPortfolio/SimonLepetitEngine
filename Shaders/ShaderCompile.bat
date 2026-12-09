@echo off
setlocal

set "VulkanDir=C:\VulkanSDK\1.4.363.1"
set "OutFileDir=%~dp0..\out\build\Win-x64-debug\Shaders"

if not defined VULKAN_SDK (
    echo ERROR: VULKAN_SDK is not defined.
    echo Install the Vulkan SDK and make sure VULKAN_SDK points to it.
    pause
    exit /b 1
)

if not exist "%VULKAN_SDK%\Bin\glslc.exe" (
    echo ERROR: glslc.exe not found in "%VULKAN_SDK%\Bin".
    pause
    exit /b 1
)

if not exist "%OutFileDir%" mkdir "%OutFileDir%"

pushd "%~dp0"

echo Compiling shader.vert...
"%VULKAN_SDK%\Bin\glslc.exe" shader.vert -o "%OutFileDir%\Vert.spv"
if errorlevel 1 goto :error

echo Compiling shader.frag...
"%VULKAN_SDK%\Bin\glslc.exe" shader.frag -o "%OutFileDir%\Frag.spv"
if errorlevel 1 goto :error

echo.
echo ========================================
echo Shaders compiled successfully.
echo ========================================
popd
pause
exit /b 0

:error
echo.
echo ERROR: Shader compilation failed.
popd
pause
exit /b 1