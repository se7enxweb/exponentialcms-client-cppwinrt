// json.h - readers of Windows.Data.Json values for the generated decoders (exponential::detail).
//
// SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
// SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
#pragma once

#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>

namespace exponential::detail
{
    using winrt::Windows::Data::Json::IJsonValue;
    using winrt::Windows::Data::Json::JsonArray;
    using winrt::Windows::Data::Json::JsonObject;
    using winrt::Windows::Data::Json::JsonValueType;

    // The member, or nullptr when the object or the member is missing.
    inline IJsonValue member(JsonObject const& o, wchar_t const* key)
    {
        if (!o)
        {
            return nullptr;
        }
        auto value = o.TryLookup(key);
        return value ? value : nullptr;
    }

    // The member unless it is missing or a JSON null.
    inline IJsonValue node(JsonObject const& o, wchar_t const* key)
    {
        auto value = member(o, key);
        return value && value.ValueType() != JsonValueType::Null ? value : nullptr;
    }

    inline JsonObject object(JsonObject const& o, wchar_t const* key)
    {
        auto value = member(o, key);
        return value && value.ValueType() == JsonValueType::Object ? value.GetObject() : nullptr;
    }

    inline JsonArray array(JsonObject const& o, wchar_t const* key)
    {
        auto value = member(o, key);
        return value && value.ValueType() == JsonValueType::Array ? value.GetArray() : nullptr;
    }

    inline std::optional<winrt::hstring> str(JsonObject const& o, wchar_t const* key)
    {
        auto value = member(o, key);
        if (value && value.ValueType() == JsonValueType::String)
        {
            return value.GetString();
        }
        return std::nullopt;
    }

    inline std::optional<double> number(JsonObject const& o, wchar_t const* key)
    {
        auto value = member(o, key);
        if (value && value.ValueType() == JsonValueType::Number)
        {
            return value.GetNumber();
        }
        return std::nullopt;
    }

    inline std::optional<int64_t> integer(JsonObject const& o, wchar_t const* key)
    {
        auto value = number(o, key);
        if (value && std::isfinite(*value))
        {
            return static_cast<int64_t>(*value);
        }
        return std::nullopt;
    }

    inline std::optional<bool> boolean(JsonObject const& o, wchar_t const* key)
    {
        auto value = member(o, key);
        if (value && value.ValueType() == JsonValueType::Boolean)
        {
            return value.GetBoolean();
        }
        return std::nullopt;
    }

    inline std::vector<winrt::hstring> strings(JsonObject const& o, wchar_t const* key)
    {
        std::vector<winrt::hstring> values;
        if (auto items = array(o, key))
        {
            for (auto const& item : items)
            {
                if (item.ValueType() == JsonValueType::String)
                {
                    values.push_back(item.GetString());
                }
            }
        }
        return values;
    }

    inline std::vector<int64_t> integers(JsonObject const& o, wchar_t const* key)
    {
        std::vector<int64_t> values;
        if (auto items = array(o, key))
        {
            for (auto const& item : items)
            {
                if (item.ValueType() == JsonValueType::Number)
                {
                    values.push_back(static_cast<int64_t>(item.GetNumber()));
                }
            }
        }
        return values;
    }
}
