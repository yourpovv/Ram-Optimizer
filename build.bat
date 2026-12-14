@echo off
setlocal
cd /d "%~dp0"

rem Usage: build.bat        builds build\optimizer.exe
rem        build.bat test   builds and runs the tests

set MODULES=src\app_usage.cpp src\auto_clean.cpp src\banner.cpp src\clean_notice.cpp src\cleaning.cpp src\drawing.cpp src\elevation.cpp src\failures.cpp src\memory_counters.cpp src\memory_tasks.cpp src\menu_painter.cpp src\optimizer.cpp src\running_parts.cpp src\savings.cpp src\settings.cpp src\startup_task.cpp src\terminal.cpp src\tray_app.cpp src\tray_icon.cpp src\tray_menu.cpp src\tray_popup.cpp src\usage_icon.cpp src\windows_support.cpp
set TESTS=tests\app_usage.test.cpp tests\auto_clean.test.cpp tests\clean_notice.test.cpp tests\memory_counters.test.cpp tests\optimizer.test.cpp tests\savings.test.cpp tests\settings.test.cpp tests\startup_task.test.cpp tests\terminal.test.cpp tests\tray_menu.test.cpp tests\support\run_tests.cpp

if not exist build\tests mkdir build\tests

where cl >nul 2>&1 && goto msvc
where g++ >nul 2>&1 && goto mingw
echo MSVC Build Tools/MinGW not installed
exit /b 1

:msvc
echo Building with MSVC...
set COMPILE=cl /std:c++17 /EHsc /O2 /MT /W4 /utf-8 /nologo /Iinclude
set LIBRARIES=Advapi32.lib Gdi32.lib Ole32.lib OleAut32.lib Shell32.lib Taskschd.lib User32.lib
if "%~1"=="test" (
    %COMPILE% /Itests %TESTS% %MODULES% %LIBRARIES% /Fo:build\tests\ /Fe:build\tests\run_tests.exe || exit /b 1
    goto run_tests
)
rc /nologo /fo build\app.res app.rc || exit /b 1
%COMPILE% src\main.cpp %MODULES% build\app.res %LIBRARIES% /Fo:build\ /Fe:build\optimizer.exe || exit /b 1
exit /b 0

:mingw
echo Building with g++...
set COMPILE=g++ -std=c++17 -O2 -s -ffunction-sections -fdata-sections -Wl,--gc-sections -Wall -Wextra -static -D_WIN32_WINNT=0x0A00 -Iinclude
set LIBRARIES=-lgdi32 -lole32 -loleaut32 -lshell32 -ltaskschd -luuid
if "%~1"=="test" (
    %COMPILE% -Itests %TESTS% %MODULES% %LIBRARIES% -o build\tests\run_tests.exe || exit /b 1
    goto run_tests
)
where windres >nul 2>&1 || (
    echo MinGW windres is required to embed app metadata
    exit /b 1
)
windres app.rc -O coff -o build\app.res || exit /b 1
rem g++ links its own manifest, which clashes with app.manifest. An empty one found first replaces it.
%COMPILE% -c -x c++ NUL -o build\default-manifest.o || exit /b 1
%COMPILE% -Bbuild -municode src\main.cpp %MODULES% build\app.res %LIBRARIES% -o build\optimizer.exe || exit /b 1
exit /b 0

:run_tests
build\tests\run_tests.exe || exit /b 1
exit /b 0
