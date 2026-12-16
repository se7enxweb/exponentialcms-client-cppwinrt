// The vcpkg package builds and links: a client is made and its base address read (no network).
// SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
// SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
#include <cstdio>

#include <exponential/winrt.h>

int main()
{
    winrt::init_apartment();
    exponential::Client client{ L"https://www.example.com" };
    bool ok = client.BaseUri() == L"https://www.example.com/api/content/v1";
    std::printf("%s the vcpkg package works (contract %ls)\n", ok ? "PASS" : "FAIL", exponential::schema_hash);
    return ok ? 0 : 1;
}
