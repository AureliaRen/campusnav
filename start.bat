@echo off
rem CampusNav launcher: Qt DLLs on PATH + cwd = project root (config/db_config.ini)
setlocal
set "QT_BIN=D:\Qt\6.11.2\mingw_64\bin"
set "PATH=%QT_BIN%;%PATH%"
cd /d D:\CampusNav
start "" "D:\CampusNav\build\CampusNav.exe"
endlocal
