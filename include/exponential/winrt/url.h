// url.h - the path and query of a request, with UTF-8 percent-escaping (exponential::detail::Url).
//
// SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
// SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include <winrt/base.h>

namespace exponential::detail
{
    // Escapes everything but A-Z a-z 0-9 - _ . ~ as %XX of its UTF-8 bytes.
    inline std::wstring escape(winrt::hstring const& value)
    {
        static wchar_t const hex[] = L"0123456789ABCDEF";
        std::string utf8 = winrt::to_string(value);
        std::wstring out;
        out.reserve(utf8.size() * 3);
        for (unsigned char c : utf8)
        {
            if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_'
                || c == '.' || c == '~')
            {
                out.push_back(static_cast<wchar_t>(c));
            }
            else
            {
                out.push_back(L'%');
                out.push_back(hex[c >> 4]);
                out.push_back(hex[c & 15]);
            }
        }
        return out;
    }

    class Url
    {
    public:
        void add(wchar_t const* literal) { m_text += literal; }
        void segment(int64_t value) { m_text += std::to_wstring(value); }
        void segment(winrt::hstring const& value) { m_text += escape(value); }

        void query(wchar_t const* name, winrt::hstring const& value)
        {
            m_text += m_has_query ? L'&' : L'?';
            m_has_query = true;
            m_text += name;
            m_text += L'=';
            m_text += escape(value);
        }

        void query(wchar_t const* name, int64_t value) { query(name, winrt::hstring{ std::to_wstring(value) }); }

        void query(wchar_t const* name, std::optional<winrt::hstring> const& value)
        {
            if (value)
            {
                query(name, *value);
            }
        }

        void query(wchar_t const* name, std::optional<int64_t> const& value)
        {
            if (value)
            {
                query(name, *value);
            }
        }

        winrt::hstring str() const { return winrt::hstring{ m_text }; }

    private:
        std::wstring m_text;
        bool m_has_query = false;
    };
}
