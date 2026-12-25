@echo off
call %~dp0init_env.bat
rmdir /s /q build_clang_ninja_asan
cmake -B build_clang_ninja_asan -S src -G Ninja -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_BUILD_TYPE=Release -DDUILIB_TESTS_ASAN=ON
