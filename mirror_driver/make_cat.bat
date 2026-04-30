set inf2cat_path="C:\Program Files (x86)\Windows Kits\10\bin\x86\Inf2Cat.exe"
set now_path="%~dp0"
cd /d "%~dp0"
%inf2cat_path% /driver:. /os:2000,XP_X86,Server2003_X86,XP_X64,Server2003_X64,Vista_X86,Server2008_X86,Vista_X64,Server2008_X64,7_X86,7_X64,Server2008R2_X64
