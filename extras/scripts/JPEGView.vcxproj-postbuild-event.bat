@echo off
REM Copies the license next to the program. Called after the build with the project folder and the output folder.
xcopy "%~1..\..\LICENSE.txt" "%~2" /Y /D
exit /b 0
