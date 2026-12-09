@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d C:\Users\anysz\Documents\GitHub\2D-GameEngine\cpp
cmake --build build --parallel 2>&1
