@echo off
setlocal
set "VAY_ROOT=%~dp0"
set "VAY_NODE=%VAY_ROOT%.toolchain\node\node.exe"
if not exist "%VAY_NODE%" set "VAY_NODE=node"
"%VAY_NODE%" "%VAY_ROOT%cli.mjs" %*
exit /b %errorlevel%
