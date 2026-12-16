// decode.cpp - the generated decoders against fixtures of the contract, the URL escaping, the base address and
// Task<T> (no network). Built and run on Windows in CI: ctest.
//
// SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
// SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
#include <cstdio>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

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

static void test_task()
{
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

int main()
{
    winrt::init_apartment();
    test_page();
    test_version();
    test_url_and_client();
    test_task();
    if (failures != 0)
    {
        std::printf("FAIL %d checks\n", failures);
        return 1;
    }
    std::printf("PASS the generated decoders read the fixtures; URLs, the client and Task<T> work\n");
    return 0;
}
