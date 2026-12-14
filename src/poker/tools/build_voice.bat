@echo off
call "D:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul 2>&1
cd /d d:\Game\R36S\ports
cl /nologo /EHsc /O2 /utf-8 /Fe:poker\tmp\gen_voice.exe /Fo:poker\tmp\gen_voice.obj poker\tools\gen_voice.cpp sapi.lib ole32.lib oleaut32.lib
