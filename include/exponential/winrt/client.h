// client.h - the Exponential content REST API client for C++/WinRT (Windows.Web.Http, Windows.Data.Json).
//
//     winrt::init_apartment();                                   // once per thread (a packaged app has done it)
//     exponential::Client client{ L"https://www.example.com" };
//     exponential::ContentPage page = co_await client.ListChildrenAsync(2, { .limit = 20 });
//     for (auto const& item : page.items) { ... item.name.value_or(L"") ... }
//
//     winrt::Windows::Data::Json::JsonObject body;                 // a write operation: its body as JSON
//     body.SetNamedValue(L"language", winrt::Windows::Data::Json::JsonValue::CreateStringValue(L"eng-GB"));
//     exponential::EditorialLock lock = co_await client.EditorialLockAcquireAsync(42, body);
//
// The value types and the operations are generated from the kernel's contract (api.h). Every operation is a
// coroutine: co_await it, or call .get() outside a coroutine (never on a UI thread). A failure throws
// exponential::Error (the network, TLS, the HTTP status with the problem's title, the JSON). A Client is a
// reference to shared state: copies share the connection and the settings, and it may be used from several threads.
//
// Header-only; link WindowsApp.lib (the CMake target exponential::cppwinrt does). Windows 10 1809 or later.
//
// SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
// SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Security.Cryptography.Certificates.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.System.Threading.h>
#include <winrt/Windows.Web.Http.h>
#include <winrt/Windows.Web.Http.Filters.h>
#include <winrt/Windows.Web.Http.Headers.h>

#include "exponential/winrt/api.h"

#define EXPONENTIAL_CPPWINRT_VERSION "0.0.3"

namespace exponential
{
    inline constexpr wchar_t client_version[] = L"0.0.3";

    // A failed request: status() is the HTTP status (0 when there was no answer), title() and detail() those of the
    // RFC 9457 problem the server sent, code() the HRESULT of a network or TLS failure.
    class Error : public std::runtime_error
    {
    public:
        Error(std::string const& message, int status = 0, winrt::hstring title = {}, winrt::hstring detail = {},
              winrt::hresult code = {})
            : std::runtime_error(message), m_status(status), m_title(std::move(title)), m_detail(std::move(detail)),
              m_code(code)
        {
        }

        int status() const noexcept { return m_status; }
        winrt::hstring const& title() const noexcept { return m_title; }
        winrt::hstring const& detail() const noexcept { return m_detail; }
        winrt::hresult code() const noexcept { return m_code; }
        winrt::hstring message() const { return winrt::to_hstring(what()); }

    private:
        int m_status;
        winrt::hstring m_title;
        winrt::hstring m_detail;
        winrt::hresult m_code;
    };

    class Client : public detail::ClientOperations<Client>
    {
    public:
        // base_url: L"https://www.example.com" or a full L".../api/content/v1". Throws std::invalid_argument when it
        // is not an http:// or https:// address.
        explicit Client(std::wstring_view base_url) : m(std::make_shared<State>())
        {
            std::wstring url{ base_url };
            if (url.rfind(L"https://", 0) != 0 && url.rfind(L"http://", 0) != 0)
            {
                throw std::invalid_argument("not an http:// or https:// address");
            }
            std::size_t host = url.find(L"://") + 3;
            if (host >= url.size() || url[host] == L'/' || url[host] == L':')
            {
                throw std::invalid_argument("the address has no host");
            }
            while (!url.empty() && url.back() == L'/')
            {
                url.pop_back();
            }
            if (!ends_with_api_root(url))
            {
                url += L"/api/content/v1";
            }
            m->base = winrt::hstring{ url };
            winrt::Windows::Foundation::Uri check{ m->base };   // throws on what Windows does not take as a URI
            (void) check;
            m->rebuild();
        }

        // The API root every path is relative to (https://www.example.com/api/content/v1).
        winrt::hstring BaseUri() const { return m->base; }

        // An API key (expk_...) or OAuth2 access token, sent as Authorization: Bearer; nullopt: anonymous.
        void ApiKey(std::optional<winrt::hstring> key)
        {
            std::lock_guard guard(m->lock);
            m->api_key = std::move(key);
        }

        // The siteaccess, sent as X-Siteaccess; nullopt: the one the host chooses.
        void Siteaccess(std::optional<winrt::hstring> siteaccess)
        {
            std::lock_guard guard(m->lock);
            m->siteaccess = std::move(siteaccess);
        }

        // How long to wait for an answer (default 30 seconds).
        void Timeout(std::chrono::milliseconds timeout)
        {
            std::lock_guard guard(m->lock);
            m->timeout = timeout.count() > 0 ? timeout : std::chrono::seconds(30);
        }

        // false accepts any certificate (only for a test installation with a self-signed one). Set it before the
        // first request: it makes a new connection.
        void VerifyCertificates(bool verify)
        {
            std::lock_guard guard(m->lock);
            m->verify = verify;
            m->rebuild();
        }

        // The HTTP filter the requests go through, instead of a new HttpBaseProtocolFilter: a filter of your own (a
        // proxy, logging, a test that answers itself). nullptr goes back to the default. VerifyCertificates() applies
        // only to the default filter.
        void HttpFilter(winrt::Windows::Web::Http::Filters::IHttpFilter filter)
        {
            std::lock_guard guard(m->lock);
            m->filter = std::move(filter);
            m->rebuild();
        }

        // The X-Exponential-Schema of the last answer; when it differs from exponential::schema_hash, the site serves
        // a newer contract and the client can be regenerated.
        winrt::hstring ServedSchema() const
        {
            std::lock_guard guard(m->lock);
            return m->served_schema;
        }

        // A GET of path (with its query, relative to the API root, e.g. L"/version"): the parsed JSON of a 2xx
        // answer. Throws exponential::Error.
        Task<winrt::Windows::Data::Json::IJsonValue> GetAsync(winrt::hstring path_and_query) const
        {
            Client self = *this;
            co_return co_await self.SendAsync(L"GET", std::move(path_and_query), nullptr);
        }

        // One request: method (L"GET", L"POST", L"PUT", L"PATCH", L"DELETE") on path (with its query, relative to the
        // API root). request_body, a JsonObject or a JsonValue, is sent with HttpStringContent as application/json;
        // nullptr sends none. The answer is read like a GET answer: the parsed JSON of a 2xx answer. Throws
        // exponential::Error.
        Task<winrt::Windows::Data::Json::IJsonValue> SendAsync(winrt::hstring method, winrt::hstring path_and_query,
                                                               winrt::Windows::Data::Json::IJsonValue request_body) const
        {
            using namespace winrt::Windows::Web::Http;
            using winrt::Windows::Data::Json::JsonValue;
            using winrt::Windows::Data::Json::JsonValueType;

            std::shared_ptr<State> state = m;   // the operation keeps the state alive
            HttpClient http{ nullptr };
            HttpRequestMessage request{ nullptr };
            std::chrono::milliseconds timeout;
            {
                std::lock_guard guard(state->lock);
                http = state->http;
                timeout = state->timeout;
                request = HttpRequestMessage(HttpMethod{ method },
                                             winrt::Windows::Foundation::Uri{ state->base + path_and_query });
                if (request_body)
                {
                    request.Content(HttpStringContent(request_body.Stringify(),
                                                      winrt::Windows::Storage::Streams::UnicodeEncoding::Utf8,
                                                      L"application/json"));
                }
                auto headers = request.Headers();
                headers.Accept().TryParseAdd(L"application/json");
                headers.UserAgent().TryParseAdd(winrt::hstring{ L"exponentialcms-client-cppwinrt/" }
                                                + client_version);
                if (state->api_key)
                {
                    headers.Authorization(Headers::HttpCredentialsHeaderValue(L"Bearer", *state->api_key));
                }
                if (state->siteaccess)
                {
                    headers.TryAppendWithoutValidation(L"X-Siteaccess", *state->siteaccess);
                }
            }

            // the exchange is a coroutine of its own: it catches the network's failures and throws nothing
            Exchange exchange = co_await ExchangeAsync(http, request, timeout);
            HttpResponseMessage response = exchange.response;
            winrt::hstring body = exchange.body;
            if (!response || exchange.failure_code != winrt::hresult{} || static_cast<int>(response.StatusCode()) < 200
                || static_cast<int>(response.StatusCode()) >= 300)
            {
                // exponential::Error is thrown from a thread pool callback of its own, not from inside the completion
                // handler of the HTTP operation that resumed this coroutine: 32-bit x86 programs end with a fail-fast
                // when an exception is thrown there
                co_await winrt::resume_background();
            }
            if (!response || exchange.failure_code != winrt::hresult{})
            {
                throw Error("the request to " + winrt::to_string(state->base) + " failed: "
                                + (exchange.failure.empty() ? std::string("no answer") : exchange.failure),
                            0, {}, {}, exchange.failure_code);
            }

            int status = static_cast<int>(response.StatusCode());
            {
                auto headers = response.Headers();
                std::lock_guard guard(state->lock);
                state->served_schema = headers.HasKey(L"X-Exponential-Schema")
                                           ? headers.Lookup(L"X-Exponential-Schema")
                                           : winrt::hstring{};
            }
            JsonValue value{ nullptr };
            bool parsed = JsonValue::TryParse(body, value);
            if (status < 200 || status >= 300)
            {
                // an RFC 9457 problem: its title and detail are the message
                winrt::hstring title_text, detail_text;
                if (parsed && value.ValueType() == JsonValueType::Object)
                {
                    auto problem = value.GetObject();
                    title_text = detail::str(problem, L"title").value_or(L"");
                    detail_text = detail::str(problem, L"detail").value_or(L"");
                }
                std::string message = "HTTP " + std::to_string(status);
                if (!title_text.empty())
                {
                    message += ": " + winrt::to_string(title_text);
                }
                if (!detail_text.empty())
                {
                    message += " - " + winrt::to_string(detail_text);
                }
                throw Error(message, status, title_text, detail_text);
            }
            if (!parsed)
            {
                throw Error("the answer is not JSON", status);
            }
            co_return value;
        }

        // GetAsync() for an answer that must be a JSON object.
        Task<winrt::Windows::Data::Json::JsonObject> GetObjectAsync(winrt::hstring path_and_query) const
        {
            Client self = *this;
            co_return co_await self.SendObjectAsync(L"GET", std::move(path_and_query), nullptr);
        }

        // SendAsync() for an answer that must be a JSON object.
        Task<winrt::Windows::Data::Json::JsonObject> SendObjectAsync(winrt::hstring method,
                                                                     winrt::hstring path_and_query,
                                                                     winrt::Windows::Data::Json::IJsonValue body) const
        {
            Client self = *this;
            auto value = co_await self.SendAsync(std::move(method), std::move(path_and_query), std::move(body));
            if (!value || value.ValueType() != winrt::Windows::Data::Json::JsonValueType::Object)
            {
                throw Error("the answer is not a JSON object", 200);
            }
            co_return value.GetObject();
        }

        // GetAsync() as a WinRT IAsyncOperation, for code that composes WinRT operations (when_all, Completed
        // handlers). A failure is a winrt::hresult_error whose message is the one of exponential::Error.
        winrt::Windows::Foundation::IAsyncOperation<winrt::Windows::Data::Json::IJsonValue>
        GetJsonAsync(winrt::hstring path_and_query) const
        {
            Client self = *this;
            co_return co_await self.GetAsync(std::move(path_and_query));
        }

    private:
        // What one exchange with the server gave: the answer and its text, or why there is none.
        struct Exchange
        {
            winrt::Windows::Web::Http::HttpResponseMessage response{ nullptr };
            winrt::hstring body;
            std::string failure;
            winrt::hresult failure_code{};
        };

        // Sends the request and reads the answer within the timeout. Never throws: a network or TLS failure, or the
        // timeout, is in the result.
        static Task<Exchange> ExchangeAsync(winrt::Windows::Web::Http::HttpClient http,
                                            winrt::Windows::Web::Http::HttpRequestMessage request,
                                            std::chrono::milliseconds timeout)
        {
            using namespace winrt::Windows::Web::Http;

            Exchange result;
            auto timed_out = std::make_shared<std::atomic<bool>>(false);   // the timer may outlive this frame
            winrt::Windows::System::Threading::ThreadPoolTimer timer{ nullptr };
            try
            {
                auto operation = http.SendRequestAsync(request, HttpCompletionOption::ResponseContentRead);
                timer = winrt::Windows::System::Threading::ThreadPoolTimer::CreateTimer(
                    [operation, timed_out](auto&&) {
                        *timed_out = true;
                        operation.Cancel();
                    },
                    std::chrono::duration_cast<winrt::Windows::Foundation::TimeSpan>(timeout));
                result.response = co_await operation;
                timer.Cancel();
                timer = nullptr;
                result.body = co_await result.response.Content().ReadAsStringAsync();
            }
            catch (winrt::hresult_error const& e)
            {
                if (timer)
                {
                    timer.Cancel();
                }
                result.response = nullptr;
                result.failure_code = e.code();
                result.failure = *timed_out ? std::string("the server did not answer in time")
                                           : winrt::to_string(e.message());
            }
            co_return result;
        }

        struct State
        {
            mutable std::mutex lock;
            winrt::hstring base;
            std::optional<winrt::hstring> api_key;
            std::optional<winrt::hstring> siteaccess;
            std::chrono::milliseconds timeout{ std::chrono::seconds(30) };
            bool verify = true;
            winrt::Windows::Web::Http::Filters::IHttpFilter filter{ nullptr };
            winrt::hstring served_schema;
            winrt::Windows::Web::Http::HttpClient http{ nullptr };

            void rebuild()
            {
                using namespace winrt::Windows::Web::Http::Filters;
                using winrt::Windows::Security::Cryptography::Certificates::ChainValidationResult;

                if (filter)
                {
                    http = winrt::Windows::Web::Http::HttpClient(filter);
                    return;
                }
                HttpBaseProtocolFilter base;
                base.AllowUI(false);
                base.CacheControl().ReadBehavior(HttpCacheReadBehavior::MostRecent);
                if (!verify)
                {
                    auto ignorable = base.IgnorableServerCertificateErrors();
                    ignorable.Append(ChainValidationResult::Untrusted);
                    ignorable.Append(ChainValidationResult::Expired);
                    ignorable.Append(ChainValidationResult::InvalidName);
                    ignorable.Append(ChainValidationResult::IncompleteChain);
                    ignorable.Append(ChainValidationResult::WrongUsage);
                }
                http = winrt::Windows::Web::Http::HttpClient(base);
            }
        };

        static bool ends_with_api_root(std::wstring const& url)
        {
            // ".../api/content/v<digits>"
            std::size_t at = url.rfind(L"/api/content/v");
            if (at == std::wstring::npos || at + 14 >= url.size())
            {
                return false;
            }
            for (std::size_t i = at + 14; i < url.size(); i++)
            {
                if (url[i] < L'0' || url[i] > L'9')
                {
                    return false;
                }
            }
            return true;
        }

        std::shared_ptr<State> m;
    };
}
