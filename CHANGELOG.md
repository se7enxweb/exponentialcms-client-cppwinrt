# Changelog

## 0.0.1

- Added: The C++/WinRT client of the content REST API `/api/content/v1`: a header-only C++20 library on
  Windows.Web.Http.HttpClient and Windows.Data.Json whose value types, decoders and operations (`api.h`) are
  generated from the kernel's core contract (OpenAPI 3.1, schema da5fb4df49c5) by `scripts/generate.py`.
- Added: Every operation is a coroutine (`exponential::Task<T>`, co_await-able and waitable with `get()`), and
  `GetJsonAsync()` gives any path as a WinRT `IAsyncOperation<IJsonValue>`; failures throw `exponential::Error` with
  the HTTP status and the problem's title and detail.
- Added: `expcat.exe`, a console example (version, content, location, children, search, resolve).
- Added: CMake (target `exponential::cppwinrt`, an installable package), a Visual Studio solution in `msbuild/`, a
  vcpkg overlay port in `ports/` and the port prepared for the vcpkg registry in `vcpkg/upstream/`.
- Added: CI builds x64, x86 and ARM64 with CMake and x64 with MSBuild on GitHub-hosted Windows runners, runs the
  decoder test, installs the client through the vcpkg overlay port, and checks that the generated `api.h` is
  current; the Contract workflow regenerates it from the kernel's current contract.
