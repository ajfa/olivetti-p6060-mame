@echo off
cd /d "%~dp0"
type nul > "%~dp0printer.txt"
copy /y "%~dp0disks\demo-original.imd" "%~dp0disks\demo.imd" >nul
"%~dp0p6060.exe" p6060 -rompath "%~dp0roms" -inipath "%~dp0ini" -cfg_directory "%~dp0cfg" -nvram_directory "%~dp0nvram" -snapshot_directory "%~dp0snap" -flop1 "%~dp0disks\system.imd" -flop2 "%~dp0disks\demo.imd" -prin "%~dp0printer.txt" -autoboot_script "%~dp0demo.lua" -window -nomaximize -skip_gameinfo %*
if errorlevel 1 pause
