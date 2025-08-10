"C:\Program Files\Cppcheck\cppcheck.exe" "--suppress=missingIncludeSystem" -j 5 --enable=all -D_DEBUG --template=vs --check-level=exhaustive --project=InterstellarOutpost.sln --max-ctu-depth=5 -v 2>CheckCode.txt
pause
