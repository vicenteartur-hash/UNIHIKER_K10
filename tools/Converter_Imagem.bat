@echo off
title Conversor de Imagens - TelaK10
powershell -NoProfile -STA -ExecutionPolicy Bypass -File "%~dp0converter_imagem.ps1"
echo.
pause