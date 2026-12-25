# Changelog

## Unreleased

- Updated: The port prepared for the vcpkg registry (`vcpkg/upstream/`) takes v0.0.3, with the SHA512 of its tag
  archive; it named 0.0.1 until now.

## 0.0.3

- Added: The write operations of the kernel's core contract (schema `32822b8b68a6`). 0.0.2 generated only its GET
  operations: the generator skipped every operation whose method was not GET, so the drafts, versions, locks,
  locations, translations, approval, scheduling, preview token, upload and focal point operations that change content
  were missing. Every operation is generated now: GET, POST, PUT, PATCH and DELETE.
- Added: A write operation takes its request body after the path parameters as a
  `winrt::Windows::Data::Json::IJsonValue`, so a `JsonObject` or a `JsonValue` (`nullptr` or left out where the
  contract makes it optional). It is sent with `HttpStringContent` as `application/json`. The answer is read like a
  GET answer into the generated struct; a problem answer (`application/problem+json`) throws `exponential::Error`
  with its status, title and detail, as before.
- Added: `Client::SendAsync(method, path, body)` and `SendObjectAsync()`, the request every operation goes through;
  `GetAsync()` and `GetObjectAsync()` are GETs through them, unchanged.
- Added: `Client::HttpFilter()`, an `IHttpFilter` of your own (a proxy, logging, a test) instead of the default
  `HttpBaseProtocolFilter`.
- Fixed: A problem answer, or a failed request, ended a 32-bit x86 program with a fail-fast instead of throwing
  `exponential::Error`: the request coroutine was unwound with the error in flight. The request now completes with
  the error as its result (`Task<T>` takes a `co_return` of an `exception_ptr`), and the `co_await` or `get()` of the
  operation throws it as before. 0.0.2 had the same fault for any problem answer on x86.
- Updated: The decoder test sends `EditorialLockAcquireAsync()` with a JSON body through a filter that checks the
  method, the Content-Type and the body, and checks a refused write operation's problem, a problem answer of
  `SendAsync()` and a failure through three awaiting levels.
- Updated: Version 0.0.3 in VERSION, `EXPONENTIAL_CPPWINRT_VERSION`, the overlay port, the vcpkg consumer test and
  the README download links.

## 0.0.2

- Updated: The client is generated from the kernel's core contract `share/api/exponential-core.openapi.json`
  (schema `32822b8b68a6`, published by se7enxweb/exponential since `d867300022`, before `da5fb4df49c5`), the read API with the editorial, media and access feature sets. The scripts take
  `CONTRACT=core|extended` (default core).
- Added: The operations of the editorial, media and access feature sets: drafts, versions, diff, locks, locations,
  translations, approval, scheduling, preview tokens, uploads, image aliases and focal points, access checks.
- Updated: `GET /resolve` takes `urlAlias`; `path` is deprecated and still accepted.
- Updated: `Content` is one object schema instead of an `allOf`, every cacheable GET takes `If-None-Match`, and eztags
  fields carry `<field>_tags`.
- Updated: `ResolvePathAsync` takes its address in `ResolvePathParams` (`url_alias`, and the deprecated `path`), as both
  are optional in the contract; `expcat resolve` passes the address as both, so it reads the same content from kernels
  before the 6.0.15 contract and current ones.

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
