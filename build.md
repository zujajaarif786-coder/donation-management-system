# Manual build instructions (no CMake)

Useful for understanding exactly which flags are required, or if CMake isn't available.

## macOS (Homebrew paths)

```bash
g++ -std=c++17 -O2 \
    -Iinclude \
    -I$(brew --prefix mysql-connector-c++)/include \
    -I$(brew --prefix nlohmann-json)/include \
    $(python3-config --includes) \
    src/main.cpp src/Donor.cpp src/DatabaseManager.cpp src/AnalyticsEngine.cpp \
    -o donation_management_system \
    -L$(brew --prefix mysql-connector-c++)/lib -lmysqlcppconn \
    $(python3-config --ldflags --embed)
```

## Windows (MSVC, Developer Command Prompt, vcpkg-installed deps)

```powershell
cl /std:c++17 /EHsc /O2 ^
   /I include ^
   /I C:\vcpkg\installed\x64-windows\include ^
   src\main.cpp src\Donor.cpp src\DatabaseManager.cpp src\AnalyticsEngine.cpp ^
   /link /LIBPATH:C:\vcpkg\installed\x64-windows\lib ^
   mysqlcppconn.lib python3xx.lib ^
   /out:donation_management_system.exe
```

Replace `python3xx.lib` with your installed version, e.g. `python311.lib`.

## Notes

- `python3-config --embed` is required on Python ≥ 3.8 to link the interpreter library correctly. The `--embed` flag only exists from 3.8 onward — drop it for older versions.
- If `nlohmann-json` isn't available via your package manager, vendor the single header instead:
  ```bash
  mkdir -p third_party/json/single_include/nlohmann
  curl -L -o third_party/json/single_include/nlohmann/json.hpp \
      https://raw.githubusercontent.com/nlohmann/json/develop/single_include/nlohmann/json.hpp
  ```
- If MySQL Connector/C++ isn't found automatically by CMake:
  ```bash
  cmake -B build -DMYSQLCPPCONN_ROOT=/path/to/mysql-connector-cpp
  ```
