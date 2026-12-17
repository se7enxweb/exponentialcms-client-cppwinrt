// expcat - read an Exponential installation from the console, with the C++/WinRT client.
//
//   expcat <url> version
//   expcat <url> content <id>
//   expcat <url> location <id>
//   expcat <url> children <location id> [limit]
//   expcat <url> search <text> [limit]
//   expcat <url> resolve <path>
//
// The environment variables EXP_API_KEY and EXP_SITEACCESS add an API key and a siteaccess. The same commands as the
// expcat of the C clients (Win32, DOS, Amiga). Each operation is a coroutine; main() waits for it with get().
//
// SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
// SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <fcntl.h>
#include <io.h>
#include <string>

#include "exponential/winrt.h"

using namespace exponential;

static std::wstring text(std::optional<winrt::hstring> const& value)
{
    return value ? std::wstring{ *value } : std::wstring{};
}

static long long number(std::optional<int64_t> const& value)
{
    return value ? static_cast<long long>(*value) : -1;
}

static void print_content(Content const& c)
{
    wprintf(L"%ls\n  id %lld, class %ls", text(c.name).c_str(), number(c.id), text(c.class_identifier).c_str());
    if (c.location)
    {
        wprintf(L", location %lld (parent %lld)", number(c.location->id), number(c.location->parent_id));
    }
    wprintf(L"\n  %ls\n", text(c.url).c_str());
    if (!c.fields || c.fields.ValueType() != winrt::Windows::Data::Json::JsonValueType::Object)
    {
        return;
    }
    for (auto const& field : c.fields.GetObject())
    {
        auto value = field.Value();
        std::optional<winrt::hstring> shown;
        if (value.ValueType() == winrt::Windows::Data::Json::JsonValueType::String)
        {
            shown = value.GetString();
        }
        else if (value.ValueType() == winrt::Windows::Data::Json::JsonValueType::Object)
        {
            shown = detail::str(value.GetObject(), L"text");   // a rich text field
        }
        if (shown && !shown->empty())
        {
            wprintf(L"  %ls: %ls\n", field.Key().c_str(), shown->c_str());
        }
    }
}

static void print_page(ContentPage const& page)
{
    for (auto const& c : page.items)
    {
        wprintf(L"%6lld  %-20.20ls %ls\n", c.location ? number(c.location->id) : number(c.main_location_id),
                text(c.class_identifier).c_str(), text(c.name).c_str());
    }
    wprintf(L"%zu of %lld\n", page.items.size(), number(page.total));
}

static int usage()
{
    fwprintf(stderr, L"expcat %hs (contract %ls)\n"
                     L"usage: expcat <url> version | content <id> | location <id> | children <id> [limit]\n"
                     L"                    | search <text> [limit] | resolve <path>\n",
             EXPONENTIAL_CPPWINRT_VERSION, schema_hash);
    return 2;
}

int wmain(int argc, wchar_t** argv)
{
    // Unicode to the console, UTF-8 to a file or a pipe
    _setmode(_fileno(stdout), _O_U8TEXT);
    _setmode(_fileno(stderr), _O_U8TEXT);
    if (argc < 3)
    {
        return usage();
    }
    winrt::init_apartment();
    try
    {
        Client client{ argv[1] };
        if (wchar_t const* key = _wgetenv(L"EXP_API_KEY"))
        {
            client.ApiKey(winrt::hstring{ key });
        }
        if (wchar_t const* siteaccess = _wgetenv(L"EXP_SITEACCESS"))
        {
            client.Siteaccess(winrt::hstring{ siteaccess });
        }
        std::wstring command = argv[2];
        long long limit = argc > 4 ? _wtoll(argv[4]) : 25;

        if (command == L"version")
        {
            Version v = client.GetVersionAsync().get();
            wprintf(L"kernel %ls, API %lld, siteaccess %ls, %lld classes\n", text(v.kernel).c_str(), number(v.api),
                    text(v.siteaccess).c_str(), number(v.classes));
            wprintf(L"contract %ls (this client: %ls)\n", text(v.schema_hash).c_str(), schema_hash);
        }
        else if ((command == L"content" || command == L"location") && argc > 3)
        {
            Content c = command == L"content" ? client.GetContentAsync(_wtoll(argv[3])).get()
                                              : client.GetLocationAsync(_wtoll(argv[3])).get();
            print_content(c);
        }
        else if (command == L"children" && argc > 3)
        {
            print_page(client.ListChildrenAsync(_wtoll(argv[3]), { .limit = limit }).get());
        }
        else if (command == L"search" && argc > 3)
        {
            print_page(client.SearchAsync(winrt::hstring{ argv[3] }, { .limit = limit }).get());
        }
        else if (command == L"resolve" && argc > 3)
        {
            // the alias as urlAlias and as path: a kernel before the 6.0.15 contract knows only path
            winrt::hstring alias{ argv[3] };
            print_content(client.ResolvePathAsync({ .url_alias = alias, .path = alias }).get());
        }
        else
        {
            return usage();
        }
        auto served = client.ServedSchema();
        if (!served.empty() && served != schema_hash)
        {
            fwprintf(stderr, L"expcat: note: the site serves contract %ls, this client was made from %ls\n",
                     served.c_str(), schema_hash);
        }
        return 0;
    }
    catch (Error const& e)
    {
        fwprintf(stderr, L"expcat: %ls\n", e.message().c_str());
    }
    catch (std::invalid_argument const& e)
    {
        fwprintf(stderr, L"expcat: %hs: %ls\n", e.what(), argv[1]);
    }
    catch (winrt::hresult_error const& e)
    {
        fwprintf(stderr, L"expcat: %ls\n", e.message().c_str());
    }
    return 1;
}
