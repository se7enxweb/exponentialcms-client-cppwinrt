// decode.cpp - the generated decoders against fixtures of the contract, the URL escaping, the base address,
// Task<T>, and a write operation through an HTTP filter that answers itself (no network). Built and run on Windows
// in CI: ctest.
//
// SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
// SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

#include "exponential/winrt.h"

using namespace exponential;
using winrt::Windows::Data::Json::JsonObject;

static int failures = 0;

#define CHECK(cond)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond);                                                 \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

static JsonObject fixture(char const* name)
{
    std::ifstream file(std::string("tests/fixtures/") + name, std::ios::binary);
    std::stringstream buffer;
    buffer << file.rdbuf();
    return JsonObject::Parse(winrt::to_hstring(buffer.str()));
}

static void test_page()
{
    ContentPage page;
    detail::read(fixture("children.json"), page);
    CHECK(page.items.size() == 2);
    CHECK(page.total == 3);
    CHECK(page.limit == 2);
    CHECK(page.next_cursor == winrt::hstring(L"ZXhwOjA="));
    CHECK(page.links && !page.links->prev);
    Content const& first = page.items[0];
    Content const& second = page.items[1];
    CHECK(first.id == 87);
    CHECK(first.name == winrt::hstring(L"Fit & Healthy"));
    CHECK(first.languages.size() == 2 && first.languages[1] == L"ger-DE");
    CHECK(first.location && first.location->id == 89 && first.location->parent_id == 2);
    CHECK(first.location->hidden == false);
    CHECK(first.fields.GetObject().GetNamedString(L"title") == L"Fit & Healthy");
    CHECK(!second.location);
    CHECK(!second.owner_id);
    CHECK(!second.published);
    // UTF-8 from \u escapes and a surrogate pair
    CHECK(second.name == winrt::hstring(L"Grüße aus Köln \U0001F600"));
    auto body = second.fields.GetObject().GetNamedObject(L"body");
    CHECK(body.GetNamedString(L"text") == L"Hello \"Amiga\"\nSecond line");
    CHECK(second.fields.GetObject().GetNamedObject(L"rating").GetNamedNumber(L"average") == 4.5);
}

static void test_version()
{
    Version v;
    detail::read(fixture("version.json"), v);
    CHECK(v.api == 1);
    CHECK(v.api_versions.size() == 1 && v.api_versions[0] == 1);
    CHECK(v.openapi && v.openapi->hash == winrt::hstring(L"89e87004e090"));
    CHECK(v.graphql && v.graphql->enabled == true);
    CHECK(v.kernel == winrt::hstring(L"6.0.15stable"));
    CHECK(v.classes == 95);
}

static void test_url_and_client()
{
    detail::Url url;
    url.add(L"/search");
    url.query(L"q", winrt::hstring(L"café & tea"));
    url.query(L"limit", std::optional<int64_t>(10));
    url.query(L"offset", std::optional<int64_t>());
    url.query(L"class", std::optional<winrt::hstring>());
    CHECK(url.str() == L"/search?q=caf%C3%A9%20%26%20tea&limit=10");

    Client c{ L"https://www.example.com:8443/" };
    CHECK(c.BaseUri() == L"https://www.example.com:8443/api/content/v1");
    Client d{ L"http://www.example.com/api/content/v2" };
    CHECK(d.BaseUri() == L"http://www.example.com/api/content/v2");
    bool refused = false;
    try
    {
        Client bad{ L"ftp://www.example.com" };
    }
    catch (std::invalid_argument const&)
    {
        refused = true;
    }
    CHECK(refused);
}

static Task<int> add_later(int a, int b)
{
    co_await winrt::resume_background();
    co_return a + b;
}

static Task<int> twice(int a)
{
    int x = co_await add_later(a, a);
    co_return x * 2;
}

static Task<int> fails()
{
    co_await winrt::resume_background();
    throw Error("the expected failure", 404);
}

static Task<int> fails_deeper(int levels)
{
    if (levels == 0)
    {
        co_await winrt::resume_background();
        throw Error("the expected failure", 404);
    }
    int x = co_await fails_deeper(levels - 1);
    co_return x;
}

static void test_task()
{
    bool nested = false;
    try
    {
        fails_deeper(3).get();
    }
    catch (Error const& e)
    {
        nested = e.status() == 404;
    }
    CHECK(nested);
    CHECK(twice(3).get() == 12);
    bool caught = false;
    try
    {
        fails().get();
    }
    catch (Error const& e)
    {
        caught = e.status() == 404 && std::string(e.what()) == "the expected failure";
    }
    CHECK(caught);
}

// An HTTP filter that records the request and answers it itself: a lock for POST .../editorial/objects/42/lock with
// the expected JSON body, an RFC 9457 problem for anything else.
struct Recorder : winrt::implements<Recorder, winrt::Windows::Web::Http::Filters::IHttpFilter>
{
    winrt::hstring method, uri, content_type, body;

    winrt::Windows::Foundation::IAsyncOperationWithProgress<winrt::Windows::Web::Http::HttpResponseMessage,
                                                            winrt::Windows::Web::Http::HttpProgress>
    SendRequestAsync(winrt::Windows::Web::Http::HttpRequestMessage request)
    {
        using namespace winrt::Windows::Web::Http;
        using winrt::Windows::Storage::Streams::UnicodeEncoding;
        // answer from the thread pool, as a network would: a filter must not complete its operation synchronously
        co_await winrt::resume_background();
        method = request.Method().Method();
        uri = request.RequestUri().AbsoluteUri();
        content_type = {};
        body = {};
        if (auto content = request.Content())
        {
            if (auto type = content.Headers().ContentType())
            {
                content_type = type.MediaType();
            }
            body = co_await content.ReadAsStringAsync();
        }
        std::wstring_view path{ uri };
        bool lock = method == L"POST" && path.ends_with(L"/api/content/v1/editorial/objects/42/lock");
        HttpResponseMessage response{ lock ? HttpStatusCode::Ok : HttpStatusCode::NotFound };
        response.RequestMessage(request);
        response.Content(HttpStringContent(
            lock ? L"{\"objectId\":42,\"language\":\"eng-GB\",\"held\":true,\"userId\":14,\"userName\":\"Administrator\","
                   L"\"acquired\":\"2026-12-18T10:00:00+00:00\",\"expires\":\"2026-12-18T10:30:00+00:00\",\"mine\":true}"
                 : L"{\"type\":\"about:blank\",\"title\":\"Not found\",\"status\":404,\"code\":\"not_found\"}",
            UnicodeEncoding::Utf8, L"application/json"));
        co_return response;
    }

    void Close()
    {
    }
};

static void test_write_operation()
{
    auto recorder = winrt::make_self<Recorder>();
    Client client{ L"https://www.example.com" };
    client.HttpFilter(recorder.as<winrt::Windows::Web::Http::Filters::IHttpFilter>());

    // POST with a JSON body: the method, the Content-Type and the body reach the wire; the answer is decoded
    JsonObject body;
    body.SetNamedValue(L"language", winrt::Windows::Data::Json::JsonValue::CreateStringValue(L"eng-GB"));
    EditorialLock lock = client.EditorialLockAcquireAsync(42, body).get();
    CHECK(recorder->method == L"POST");
    CHECK(recorder->uri == L"https://www.example.com/api/content/v1/editorial/objects/42/lock");
    CHECK(recorder->content_type == L"application/json");
    JsonObject sent{ nullptr };
    CHECK(JsonObject::TryParse(recorder->body, sent) && sent.Size() == 1
          && sent.GetNamedString(L"language") == L"eng-GB");
    CHECK(lock.object_id == 42);
    CHECK(lock.language == winrt::hstring(L"eng-GB"));
    CHECK(lock.held == true && lock.mine == true);

    // diagnostics: the problem answer one level at a time
    for (int level = 0; level < 3; level++)
    {
        std::printf("problem answer, level %d\n", level);
        try
        {
            if (level == 0)
            {
                client.SendAsync(L"POST", L"/missing", nullptr).get();
            }
            else if (level == 1)
            {
                client.SendObjectAsync(L"POST", L"/missing", nullptr).get();
            }
            else
            {
                client.EditorialLockReleaseAsync(43).get();
            }
            std::printf("  no exception\n");
        }
        catch (Error const& e)
        {
            std::printf("  caught %s\n", e.what());
        }
        catch (...)
        {
            std::printf("  caught something else\n");
        }
    }

    // an optional body left out: no content is sent; the problem answer is an exponential::Error
    bool caught = false;
    try
    {
        client.EditorialLockReleaseAsync(43).get();
    }
    catch (Error const& e)
    {
        caught = e.status() == 404 && e.title() == L"Not found";
    }
    CHECK(caught);
    CHECK(recorder->method == L"POST");
    CHECK(recorder->content_type.empty() && recorder->body.empty());
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);   // a crash still shows the checks that failed before it
    std::set_terminate([] {
        std::printf("FAIL terminate: ");
        try
        {
            if (auto e = std::current_exception())
            {
                std::rethrow_exception(e);
            }
            std::printf("no exception\n");
        }
        catch (winrt::hresult_error const& e)
        {
            std::printf("hresult_error 0x%08x %s\n", static_cast<unsigned>(static_cast<int32_t>(e.code())),
                        winrt::to_string(e.message()).c_str());
        }
        catch (std::exception const& e)
        {
            std::printf("%s\n", e.what());
        }
        catch (...)
        {
            std::printf("an unknown exception\n");
        }
        std::abort();
    });
    winrt::init_apartment();
    test_page();
    test_version();
    test_url_and_client();
    test_task();
    test_write_operation();
    if (failures != 0)
    {
        std::printf("FAIL %d checks\n", failures);
        return 1;
    }
    std::printf("PASS the generated decoders read the fixtures; URLs, the client, Task<T> and a write operation work\n");
    return 0;
}
