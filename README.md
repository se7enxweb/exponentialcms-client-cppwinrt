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

- TypeScript: [@exponentialcms/client-typescript](https://www.npmjs.com/package/@exponentialcms/client-typescript) on npm
- Dart and Flutter: [exponentialcms_client](https://pub.dev/packages/exponentialcms_client) on pub.dev
- PHP: [se7enxweb/exponentialcms-client-php](https://packagist.org/packages/se7enxweb/exponentialcms-client-php) on Packagist
- Python: [exponentialcms-client](https://pypi.org/project/exponentialcms-client/) on PyPI
- Ruby: [exponentialcms-client](https://rubygems.org/gems/exponentialcms-client) on RubyGems
- Rust: [exponentialcms-client](https://crates.io/crates/exponentialcms-client) on crates.io
- Go: [exponentialcms-client-go](https://pkg.go.dev/github.com/se7enxweb/exponentialcms-client-go)
- .NET (C#): [ExponentialCMS.Client](https://www.nuget.org/packages/ExponentialCMS.Client) on NuGet
- PowerShell: [ExponentialCMS](https://www.powershellgallery.com/packages/ExponentialCMS) on the PowerShell Gallery, built on the .NET client
- Kotlin and Java (Android, JVM): [earth.exponential:exponentialcms-client](https://central.sonatype.com/artifact/earth.exponential/exponentialcms-client) on Maven Central
- Swift and Objective-C: [exponentialcms-client-swift](https://swiftpackageindex.com/se7enxweb/exponentialcms-client-swift) for Swift Package Manager
- C++/Qt (KDE): [exponentialcms-client-qt](https://github.com/se7enxweb/exponentialcms-client-qt)
- Vala/GObject (GNOME): [exponentialcms-client-vala](https://github.com/se7enxweb/exponentialcms-client-vala)
- C for Windows (WinHTTP; Windows 2000 to 11): [exponentialcms-client-win32](https://github.com/se7enxweb/exponentialcms-client-win32)
- C for 32-bit DOS (DJGPP, Watt-32): [exponentialcms-client-dos](https://github.com/se7enxweb/exponentialcms-client-dos)
- Haiku: [exponentialcms-client-haiku](https://github.com/se7enxweb/exponentialcms-client-haiku), native C++ on the Network Kit
- Amiga: [exponentialcms-client-amiga](https://github.com/se7enxweb/exponentialcms-client-amiga), AmigaOS 3.x, 4.x and MorphOS
- A Flutter reader app built on the Dart client: [exponentialcms-example-flutter](https://github.com/se7enxweb/exponentialcms-example-flutter)

## Versions

The first version is 0.0.1 (`VERSION`). A version is a tag `v<version>` on `main`; a published version is never
changed or replaced.

## Licensing

MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later, at your choice. See [LICENSING.md](LICENSING.md).
