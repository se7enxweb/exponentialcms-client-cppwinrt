# exponentialcms-client-cppwinrt

The C++/WinRT client of the [Exponential](https://github.com/se7enxweb/exponential) content REST API
(`/api/content/v1`): a header-only C++20 library on `Windows.Web.Http.HttpClient` and `Windows.Data.Json`, with
coroutines, for Win32 desktop programs and packaged apps (UWP, WinUI 3, MSIX) on Windows 10 1809 and later. It
builds with CMake and MSBuild and installs through vcpkg; `expcat.exe` is a console example.

It is generated from the kernel's headless contract: the OpenAPI 3.1 document every installation serves at
`/api/openapi.json` and the kernel keeps as `share/api/exponential-core.openapi.json` (copied to `schema/`, with
its source commit and schema hash in `schema/SOURCE.json`). `scripts/generate.py` writes
`include/exponential/winrt/api.h`: a struct and a decoder per object schema, a coroutine per operation. It walks the
contract the way the generator of the C clients ([Win32](https://github.com/se7enxweb/exponentialcms-client-win32),
[DOS](https://github.com/se7enxweb/exponentialcms-client-dos), [Amiga](https://github.com/se7enxweb/exponentialcms-client-amiga))
does, so the types have the same names and fields. The client, the JSON readers and the coroutine type are written
by hand.

## Getting started

```cpp
#include <exponential/winrt.h>

winrt::Windows::Foundation::IAsyncAction ListAsync()
{
    exponential::Client client{ L"https://www.example.com" };
    exponential::ContentPage page = co_await client.ListChildrenAsync(2, { .limit = 20 });
    for (exponential::Content const& item : page.items)
    {
        // item.name, item.class_identifier, item.location->id, item.fields (the class's fields as JSON) ...
    }
}
```

In a console program, call `winrt::init_apartment()` first and wait with `.get()`:

```cpp
int main()
{
    winrt::init_apartment();
    exponential::Client client{ L"https://www.example.com" };
    try
    {
        exponential::Version v = client.GetVersionAsync().get();
        std::wprintf(L"%ls\n", v.kernel.value_or(L"").c_str());
    }
    catch (exponential::Error const& e)
    {
        std::wprintf(L"%ls (HTTP %d)\n", e.message().c_str(), e.status());
    }
}
```

- The operations: `GetVersionAsync`, `GetContentAsync`, `GetContentByRemoteIdAsync`, `GetLocationAsync`,
  `ListChildrenAsync`, `SearchAsync`, `ResolvePathAsync`, `ListClassesAsync`, `GetClassAsync`,
  `GetOpenApiDocumentAsync`, and `GetAsync(path)` for any other path. Path parameters and required query parameters
  are arguments; the optional ones are a `<Operation>Params` struct (`{ .lang = L"ger-DE", .limit = 10 }`).
- Each returns an `exponential::Task<T>`: it starts at once, is `co_await`-ed from any coroutine (`IAsyncAction`,
  `IAsyncOperation`, `fire_and_forget`) and waited for with `.get()` outside one (never on a UI thread). A WinRT
  `IAsyncOperation<T>` can only carry WinRT types, and the answers are C++ structs, hence the small coroutine type of
  `task.h`. `GetJsonAsync(path)` is the request as a real `IAsyncOperation<IJsonValue>`, for code that composes WinRT
  operations.
- A failure throws `exponential::Error`: `status()` (0 when there was no answer), `title()` and `detail()` of the
  RFC 9457 problem, `code()` (the HRESULT of a network or TLS failure), `message()`.
- Fields that may be null or absent are `std::optional` (strings, numbers, booleans) or `std::shared_ptr` (objects);
  lists are `std::vector`; every struct keeps the JSON it was read from in `raw`. A content's `fields` depend on its
  class and stay JSON (`IJsonValue`); a rich text field has `text` and `html`.
- `client.ApiKey(L"expk_...")` sends an API key or OAuth2 token as `Authorization: Bearer`;
  `client.Siteaccess(L"<name>")` sets `X-Siteaccess`; `client.Timeout(std::chrono::seconds(10))`;
  `client.VerifyCertificates(false)` only for a test installation with a self-signed certificate.
- `client.ServedSchema()` is the server's `X-Exponential-Schema`; when it differs from `exponential::schema_hash`,
  the site serves a newer contract and the client can be regenerated.
- A `Client` is a reference to shared state: copies share the connection and the settings, it may be used from
  several threads, and an operation keeps the state alive while it runs.
- TLS, proxies and root certificates are the system's (`HttpBaseProtocolFilter`); the HTTP cache is bypassed.

### Packaged apps

Nothing in the client needs a desktop API: `Windows.Web.Http`, `Windows.Data.Json` and `ThreadPoolTimer` are
available to UWP and WinUI apps. A packaged app needs the `internetClient` capability (and `privateNetworkClientServer`
for a site on the local network). Await the operations from the UI thread with `co_await`; they resume there.

## Install

**vcpkg** (the port in this repository, until the registry has it):

```
vcpkg install exponentialcms-client-cppwinrt --overlay-ports=<clone>/ports
```

```cmake
find_package(exponentialcms-client-cppwinrt CONFIG REQUIRED)
target_link_libraries(main PRIVATE exponential::cppwinrt)
```

**CMake** without vcpkg: `add_subdirectory(<clone>)` or `cmake --install`, then the same target. It brings C++20,
`/bigobj`, `/utf-8` and `WindowsApp.lib`.

**MSBuild**: add `<clone>/include` to the include directories, set C++20 (`/std:c++20`) and link `WindowsApp.lib`.
The C++/WinRT headers of the Windows SDK are enough; `msbuild/exponentialcms-client-cppwinrt.sln` builds the
example and the test that way. With the `Microsoft.Windows.CppWinRT` NuGet package, nothing changes.

The [releases](https://github.com/se7enxweb/exponentialcms-client-cppwinrt/releases) carry
`expclient-cppwinrt-<version>-win-x64.zip` (`-win-x86`, `-win-arm64`): `expcat.exe` and the headers.

Version 0.0.2:

- [expclient-cppwinrt-0.0.2-win-x64.zip](https://exponential.gateway.scarf.sh/exponentialcms-client-cppwinrt/v0.0.2/expclient-cppwinrt-0.0.2-win-x64.zip)
- [expclient-cppwinrt-0.0.2-win-x86.zip](https://exponential.gateway.scarf.sh/exponentialcms-client-cppwinrt/v0.0.2/expclient-cppwinrt-0.0.2-win-x86.zip)
- [expclient-cppwinrt-0.0.2-win-arm64.zip](https://exponential.gateway.scarf.sh/exponentialcms-client-cppwinrt/v0.0.2/expclient-cppwinrt-0.0.2-win-arm64.zip)

The links of every version are in its release notes. A download link has the form
`https://exponential.gateway.scarf.sh/exponentialcms-client-cppwinrt/v<version>/<file>`: it redirects to the file
of the GitHub release and counts the download in the project's download statistics.

## expcat

```
expcat https://www.example.com version
expcat https://www.example.com children 2
expcat https://www.example.com location 89
expcat https://www.example.com search windows 10
expcat https://www.example.com resolve /About
```

`set EXP_API_KEY=expk_...` and `set EXP_SITEACCESS=<name>` as in the C clients.

## Build

```
cmake -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release
msbuild msbuild\exponentialcms-client-cppwinrt.sln /p:Configuration=Release /p:Platform=x64
```

Visual Studio 2022 (CI) with a Windows SDK from 10.0.17134 on.

## How it is tested

On GitHub-hosted Windows runners: CMake builds x64, x86 and ARM64 and runs the decoder test (the generated decoders
against fixtures of the contract, the URL escaping, the base address, `Task<T>` and its exceptions) on x64 and x86;
MSBuild builds the solution and runs the test; a separate program installs the client through the vcpkg overlay
port, builds and runs. On Linux, the contract is checked as OpenAPI 3.1 and `api.h` as what it generates. Nothing
talks to a live site in CI.

## vcpkg registry

`ports/exponentialcms-client-cppwinrt` is an overlay port that installs the checkout it lives in.
`vcpkg/upstream/ports/exponentialcms-client-cppwinrt` is the port prepared for
[microsoft/vcpkg](https://github.com/microsoft/vcpkg): it takes the release tag from GitHub (`vcpkg_from_github`
with the archive's SHA512). To submit it, copy it to `ports/` of a vcpkg fork, run
`vcpkg x-add-version exponentialcms-client-cppwinrt`, check it with
`vcpkg install exponentialcms-client-cppwinrt --overlay-ports=ports` on x64-windows, x86-windows and arm64-windows,
and open the pull request. It has not been submitted.

## The contract, and your own classes

The Contract workflow takes the kernel's current contract every day, validates it as OpenAPI 3.1, regenerates
`api.h` and opens a pull request; CI fails when the committed `api.h` differs from what the contract generates. A
site's own content classes are in its document (`https://www.example.com/api/openapi.json`); run
`scripts/generate.py` with that file to generate structs for them as well. Generating needs Python 3; building the
client does not.

## More

- The headless guide: [doc/eng-us/headless](https://github.com/se7enxweb/exponential/tree/main/doc/eng-us/headless)
  in the kernel repository, and [eZpedia: Exponential headless](https://ezpedia.exponential.earth/en/exp/headless).

## Other clients

The same contract, generated for other platforms. The contract itself is described in the
[headless guides](https://github.com/se7enxweb/exponential/tree/main/doc/eng-us/headless) and on
[eZpedia](https://ezpedia.exponential.earth/en/exp/headless).

- **TypeScript**: typed client for browsers, Node.js and edge runtimes. `npm install @exponentialcms/client-typescript` from [npm](https://www.npmjs.com/package/@exponentialcms/client-typescript), source [exponentialcms-client-typescript](https://github.com/se7enxweb/exponentialcms-client-typescript).
- **Dart and Flutter**: client for Dart and Flutter apps on every Flutter platform. `dart pub add exponentialcms_client` from [pub.dev](https://pub.dev/packages/exponentialcms_client), source [exponentialcms-client-dart](https://github.com/se7enxweb/exponentialcms-client-dart).
- **PHP**: client for PHP applications. `composer require se7enxweb/exponentialcms-client-php` from [Packagist](https://packagist.org/packages/se7enxweb/exponentialcms-client-php), source [exponentialcms-client-php](https://github.com/se7enxweb/exponentialcms-client-php).
- **Python**: client for Python, also from PyQt and PyGObject applications. `pip install exponentialcms-client` from [PyPI](https://pypi.org/project/exponentialcms-client/), source [exponentialcms-client-python](https://github.com/se7enxweb/exponentialcms-client-python).
- **Swift and Objective-C**: Swift package for Linux and Apple platforms, with an Objective-C bridge and SwiftUI examples. `.package(url: "https://github.com/se7enxweb/exponentialcms-client-swift.git", from: "0.0.2")` from [Swift Package Index](https://swiftpackageindex.com/se7enxweb/exponentialcms-client-swift), source [exponentialcms-client-swift](https://github.com/se7enxweb/exponentialcms-client-swift).
- **.NET (C#)**: client for .NET 8 and .NET Standard 2.0 (.NET Framework 4.6.2+, Unity, MAUI). `dotnet add package ExponentialCMS.Client` from [NuGet](https://www.nuget.org/packages/ExponentialCMS.Client), source [exponentialcms-client-dotnet](https://github.com/se7enxweb/exponentialcms-client-dotnet).
- **PowerShell**: module on the .NET client for Windows PowerShell 5.1 and PowerShell 7. `Install-Module ExponentialCMS` from [PowerShell Gallery](https://www.powershellgallery.com/packages/ExponentialCMS), source [exponentialcms-powershell](https://github.com/se7enxweb/exponentialcms-powershell).
- **Rust**: async client on reqwest and Tokio, with an optional blocking feature ([docs.rs](https://docs.rs/exponentialcms-client/0.0.1/exponentialcms_client/)). `cargo add exponentialcms-client` from [crates.io](https://crates.io/crates/exponentialcms-client), source [exponentialcms-client-rust](https://github.com/se7enxweb/exponentialcms-client-rust).
- **Go**: client on the standard library's net/http. `go get github.com/se7enxweb/exponentialcms-client-go@v0.0.1` from [pkg.go.dev](https://pkg.go.dev/github.com/se7enxweb/exponentialcms-client-go), source [exponentialcms-client-go](https://github.com/se7enxweb/exponentialcms-client-go).
- **Zig**: native client on std.http.Client and std.json for Zig 0.17 and 0.16. `zig fetch --save git+https://github.com/se7enxweb/exponentialcms-client-zig#v0.0.1` from [GitHub releases](https://github.com/se7enxweb/exponentialcms-client-zig/releases), source [exponentialcms-client-zig](https://github.com/se7enxweb/exponentialcms-client-zig).
- **WebAssembly (WASI)**: WASI 0.2 component built from the Rust client on wasi-http, for wasmtime, jco (Node.js and browsers), Spin and wasmCloud. `wkg oci pull ghcr.io/se7enxweb/exponentialcms-client-wasm:0.0.1` from [GitHub Container Registry](https://github.com/se7enxweb/exponentialcms-client-wasm/pkgs/container/exponentialcms-client-wasm), source [exponentialcms-client-wasm](https://github.com/se7enxweb/exponentialcms-client-wasm).
- **Kotlin and Java**: client for Android (API 24+) and the JVM (11+). `implementation("earth.exponential:exponentialcms-client:0.0.1")` from [Maven Central](https://central.sonatype.com/artifact/earth.exponential/exponentialcms-client), source [exponentialcms-client-kotlin](https://github.com/se7enxweb/exponentialcms-client-kotlin).
- **Java**: pure Java client for Java 11+ on java.net.http and Jackson, synchronous and CompletableFuture, with a JPMS module. `implementation("earth.exponential:exponentialcms-client-java:0.0.1")` from [Maven Central](https://central.sonatype.com/artifact/earth.exponential/exponentialcms-client-java), source [exponentialcms-client-java](https://github.com/se7enxweb/exponentialcms-client-java).
- **Ruby**: client for Ruby 3.1+ on Faraday 2. `gem install exponentialcms-client` from [RubyGems](https://rubygems.org/gems/exponentialcms-client), source [exponentialcms-client-ruby](https://github.com/se7enxweb/exponentialcms-client-ruby).
- **Elixir and Erlang**: client on Req and Finch with Telemetry events, and the module exponentialcms for Erlang and rebar3. `{:exponentialcms_client, "~> 0.0.1"}` from [Hex](https://hex.pm/packages/exponentialcms_client), source [exponentialcms-client-elixir](https://github.com/se7enxweb/exponentialcms-client-elixir).
- **Lua**: client for Lua 5.1 to 5.4 and LuaJIT, on OpenResty (lua-resty-http), LuaSocket and Neovim. From [GitHub releases](https://github.com/se7enxweb/exponentialcms-client-lua/releases), source [exponentialcms-client-lua](https://github.com/se7enxweb/exponentialcms-client-lua).
- **Perl**: CPAN distribution for Perl 5.16 and later, on HTTP::Tiny, LWP or Mojo::UserAgent. From [GitHub releases](https://github.com/se7enxweb/exponentialcms-client-perl/releases), source [exponentialcms-client-perl](https://github.com/se7enxweb/exponentialcms-client-perl).
- **Tcl**: package for Tcl 8.6 and 9, on the http and tls packages. From [GitHub releases](https://github.com/se7enxweb/exponentialcms-client-tcl/releases), source [exponentialcms-client-tcl](https://github.com/se7enxweb/exponentialcms-client-tcl).
- **R**: R package on httr2, with content lists as data frames (tibbles when installed). From [GitHub releases](https://github.com/se7enxweb/exponentialcms-client-r/releases), source [exponentialcms-client-r](https://github.com/se7enxweb/exponentialcms-client-r).
- **Julia**: Julia package ExponentialCMS on HTTP.jl and JSON3, with typed results. From [GitHub releases](https://github.com/se7enxweb/exponentialcms-client-julia/releases), source [exponentialcms-client-julia](https://github.com/se7enxweb/exponentialcms-client-julia).
- **D**: DUB package on Phobos (std.net.curl, std.json) for DMD and LDC on Linux, macOS and Windows. From [GitHub releases](https://github.com/se7enxweb/exponentialcms-client-d/releases), source [exponentialcms-client-d](https://github.com/se7enxweb/exponentialcms-client-d).
- **C++/Qt**: library for KDE and other Qt 5 and Qt 6 applications, built with CMake. From [GitHub releases](https://exponential.gateway.scarf.sh/exponentialcms-client-qt/releases), source [exponentialcms-client-qt](https://github.com/se7enxweb/exponentialcms-client-qt).
- **Vala/GObject**: library for GNOME applications, built with Meson. From [GitHub releases](https://exponential.gateway.scarf.sh/exponentialcms-client-vala/releases), source [exponentialcms-client-vala](https://github.com/se7enxweb/exponentialcms-client-vala).
- **Haiku**: native C++ on the Network Kit, with a HaikuPorts recipe. From [GitHub releases](https://exponential.gateway.scarf.sh/exponentialcms-client-haiku/releases), source [exponentialcms-client-haiku](https://github.com/se7enxweb/exponentialcms-client-haiku).
- **Amiga**: C89 library for AmigaOS 3.x with HTTPS through AmiSSL, also AmigaOS 4.x and MorphOS, as LHA archives. From [GitHub releases](https://exponential.gateway.scarf.sh/exponentialcms-client-amiga/releases), source [exponentialcms-client-amiga](https://github.com/se7enxweb/exponentialcms-client-amiga).
- **C++/WinRT** (this repo): header-only client for Windows 10 1809+ desktop and packaged apps, with a vcpkg port. From [GitHub releases](https://exponential.gateway.scarf.sh/exponentialcms-client-cppwinrt/releases), source [exponentialcms-client-cppwinrt](https://github.com/se7enxweb/exponentialcms-client-cppwinrt).
- **C++**: standard C++17 library on libcurl and nlohmann/json for Linux, macOS and Windows, with a CMake package, pkg-config, a vcpkg port and a Conan recipe. From [GitHub releases](https://exponential.gateway.scarf.sh/exponentialcms-client-cpp/releases), source [exponentialcms-client-cpp](https://github.com/se7enxweb/exponentialcms-client-cpp).
- **C for Windows**: WinHTTP client from Windows 7 SP1 to 11, with a legacy build for Windows 2000 to Vista. From [GitHub releases](https://exponential.gateway.scarf.sh/exponentialcms-client-win32/releases), source [exponentialcms-client-win32](https://github.com/se7enxweb/exponentialcms-client-win32).
- **C for DOS**: client for 32-bit DOS with DJGPP and Watt-32, TLS through Mbed TLS. From [GitHub releases](https://exponential.gateway.scarf.sh/exponentialcms-client-dos/releases), source [exponentialcms-client-dos](https://github.com/se7enxweb/exponentialcms-client-dos).
- **C for POSIX and embedded systems**: libexponentialcms for Linux, the BSDs, macOS and illumos (libcurl or Mbed TLS) and for ESP-IDF, Zephyr and FreeRTOS with lwIP, with expcat and the curses reader expread; the canonical copy of the shared C core. From [GitHub releases](https://exponential.gateway.scarf.sh/exponentialcms-client-c/releases), source [exponentialcms-client-c](https://github.com/se7enxweb/exponentialcms-client-c).
- **COBOL**: batch programs on fixed-length records generated from the contract: GnuCOBOL 3.x on libexponentialcms (Linux, the BSDs, macOS, Windows) and a z/OS Enterprise COBOL set on the Client Web Enablement Toolkit (HWTHTTP, HWTJSON). From [GitHub releases](https://github.com/se7enxweb/exponentialcms-client-cobol/releases), source [exponentialcms-client-cobol](https://github.com/se7enxweb/exponentialcms-client-cobol).
- **Scala**: client for Scala 3 and 2.13 on sttp client 4 and circe, for any sttp backend (JDK HTTP client, Futures, cats-effect, ZIO). `libraryDependencies += "earth.exponential" %% "exponentialcms-client-scala" % "0.0.1"` from [Maven Central](https://central.sonatype.com/artifact/earth.exponential/exponentialcms-client-scala_3), source [exponentialcms-client-scala](https://github.com/se7enxweb/exponentialcms-client-scala).
- **Flutter example**: a reader app built on the Dart client, source [exponentialcms-example-flutter](https://github.com/se7enxweb/exponentialcms-example-flutter).
- **Swift server example**: a Vapor web server that renders a site and serves JSON for apps, built on the Swift client, source [exponential-swift-server](https://github.com/se7enxweb/exponential-swift-server).

### Tools

- **Command line and shells**: `exp`, the content tree as a file system, with an interactive shell and completion for bash, zsh and fish. `pipx install exponentialcms-cli` from [PyPI](https://pypi.org/project/exponentialcms-cli/), source [exponentialcms-cli](https://github.com/se7enxweb/exponentialcms-cli).
- **DuckDB extension**: table functions exp_children, exp_search, exp_content, exp_resolve and exp_classes, with filter pushdown, paging and secrets. From [GitHub releases](https://github.com/se7enxweb/exponentialcms-duckdb/releases), source [exponentialcms-duckdb](https://github.com/se7enxweb/exponentialcms-duckdb).
- **PostgreSQL foreign data wrapper**: foreign tables exp_locations, exp_content and exp_search, IMPORT FOREIGN SCHEMA per content class, qual and LIMIT pushdown. From [GitHub releases](https://github.com/se7enxweb/exponentialcms-pg-fdw/releases), source [exponentialcms-pg-fdw](https://github.com/se7enxweb/exponentialcms-pg-fdw).

<img referrerpolicy="no-referrer-when-downgrade" src="https://static.scarf.sh/a.png?x-pxid=869297bb-1dda-405a-a9e2-5536a4422dde" alt="" />

## Versions

The first version was 0.0.1; the current one is in `VERSION`. A version is a tag `v<version>` on `main`; a published version is never
changed or replaced.

## Licensing

MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later, at your choice. See [LICENSING.md](LICENSING.md).
