@echo off
REM Build Measurement Database Manager as standalone EXE
cd /d "%~dp0"
pip install -r measurement_db\requirements.txt pyinstaller
pyinstaller --noconfirm ^
  --name MeasurementDB ^
  --windowed ^
  --onedir ^
  --add-data "config;config" ^
  --hidden-import PyQt6 ^
  --hidden-import cv2 ^
  --hidden-import pandas ^
  --hidden-import scipy ^
  --collect-all matplotlib ^
  measurement_db\app.py
echo.
echo Build output: dist\MeasurementDB\MeasurementDB.exe
pause
