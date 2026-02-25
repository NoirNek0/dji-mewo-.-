@echo off
setlocal EnableDelayedExpansion
chcp 65001 >nul

echo ================================================
echo   DJI Osmo Action Player — 一键构建 + 打包
echo ================================================
echo.

:: ── 配置区（按实际路径修改）────────────────────────────────
:: Qt 安装路径示例：C:\Qt\6.7.0\msvc2022_64
set QT_DIR=C:\Qt\6.10.2\mingw_64
:: CMake 路径（如已加入 PATH 可留空）
set CMAKE_EXE=C:\Qt\Tools\CMake_64\bin\cmake.exe
:: MinGW 编译器路径
set MINGW_DIR=C:\Qt\Tools\mingw1310_64\bin
:: 构建类型
set BUILD_TYPE=Release
:: ────────────────────────────────────────────────────────────

set SCRIPT_DIR=%~dp0
set BUILD_DIR=%SCRIPT_DIR%build
set DEPLOY_DIR=%BUILD_DIR%\deploy
set DIST_DIR=%SCRIPT_DIR%dist

:: 检查 Qt
if not exist "%QT_DIR%\bin\windeployqt.exe" (
    echo [错误] 未找到 Qt：%QT_DIR%
    echo 请修改本脚本顶部的 QT_DIR 变量。
    pause & exit /b 1
)

:: 检查 CMake
%CMAKE_EXE% --version >nul 2>&1
if errorlevel 1 (
    echo [错误] 未找到 cmake，请安装 CMake 并加入 PATH。
    pause & exit /b 1
)

:: ── 1. CMake 配置 ────────────────────────────────────────────
echo [1/4] CMake 配置...
set PATH=%MINGW_DIR%;%PATH%
"C:\Qt\Tools\CMake_64\bin\cmake.exe" -B "C:\Users\ASUS\dji-osmo-player\build" -S "C:\Users\ASUS\dji-osmo-player" -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="C:\Qt\6.10.2\mingw_64" -DCMAKE_CXX_COMPILER="C:\Qt\Tools\mingw1310_64\bin\g++.exe" -DCMAKE_MAKE_PROGRAM="C:\Qt\Tools\mingw1310_64\bin\mingw32-make.exe" -G "MinGW Makefiles"
if errorlevel 1 ( echo [错误] CMake 配置失败 & pause & exit /b 1 )

:: ── 2. 编译（windeployqt 自动输出到 build\deploy\）──────────
echo.
echo [2/4] 编译...
%CMAKE_EXE% --build "%BUILD_DIR%" --config %BUILD_TYPE%
if errorlevel 1 ( echo [错误] 编译失败 & pause & exit /b 1 )

:: ── 3. 生成 NSIS 安装包 ──────────────────────────────────────
echo.
echo [3/4] 生成安装包...
where makensis >nul 2>&1
if errorlevel 1 (
    echo [警告] 未找到 makensis，跳过安装包生成。
    echo         请安装 NSIS：https://nsis.sourceforge.io/Download
    set SKIP_NSIS=1
) else (
    makensis "%SCRIPT_DIR%installer\installer.nsi"
    if errorlevel 1 ( echo [错误] NSIS 打包失败 & pause & exit /b 1 )
    set SKIP_NSIS=0
)

:: ── 4. 整理到 dist\ ──────────────────────────────────────────
echo.
echo [4/4] 整理交付目录 dist\...
if exist "%DIST_DIR%" rmdir /s /q "%DIST_DIR%"
mkdir "%DIST_DIR%"

:: 复制可直接运行的程序（EXE + Qt DLL）
xcopy /e /i /q "%DEPLOY_DIR%\*" "%DIST_DIR%\DJI Osmo Player\"
echo     已复制：可执行程序  →  dist\DJI Osmo Player\

:: 复制安装包
if "!SKIP_NSIS!"=="0" (
    copy /y "%BUILD_DIR%\DJI_Osmo_Action_Player_*_Setup.exe" "%DIST_DIR%\" >nul
    echo     已复制：安装包        →  dist\
)

:: 写一个说明文件
(
echo DJI Osmo Action Player — 交付包
echo ================================
echo.
echo 目录说明：
echo   DJI Osmo Player\        直接运行版（无需安装，双击 DjiOsmoPlayer.exe）
echo   DJI_Osmo_*_Setup.exe    安装包（安装后在桌面创建快捷方式）
echo.
echo 使用方法：
echo   1. 双击 EXE 直接运行，或运行安装包安装到系统
echo   2. 点击"打开文件夹"选择 DJI 视频目录
echo   3. 插入 DJI 相机（U 盘模式）会自动弹出加载提示
echo.
echo 版本：1.0.0
) > "%DIST_DIR%\使用说明.txt"

echo.
echo ================================================
echo   完成！交付目录：%DIST_DIR%
echo ================================================
echo.
explorer "%DIST_DIR%"
pause
