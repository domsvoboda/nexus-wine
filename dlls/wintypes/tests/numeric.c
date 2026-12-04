/*
 * PropertyValue numeric coercion
 *
 * Copyright 2026 Samuel Lopez
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 */

#define COBJMACROS
#include <stdarg.h>
#include <limits.h>
#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "roapi.h"
#include "initguid.h"
#define WIDL_using_Windows_Foundation
#include "windows.foundation.h"
#include "wine/test.h"

static void test_int32_widening(IPropertyValueStatics *statics)
{
    static const INT32 inputs[] = {0, -1, 42, INT_MIN, INT_MAX};
    IInspectable *inspectable;
    IPropertyValue *property;
    PropertyType type;
    unsigned int i;
    INT64 value;
    HRESULT hr;

    for (i = 0; i < ARRAY_SIZE(inputs); ++i)
    {
        hr = IPropertyValueStatics_CreateInt32(statics, inputs[i], &inspectable);
        ok(hr == S_OK, "CreateInt32 failed, hr %#lx.\n", hr);
        if (FAILED(hr)) continue;
        hr = IInspectable_QueryInterface(inspectable, &IID_IPropertyValue, (void **)&property);
        IInspectable_Release(inspectable);
        ok(hr == S_OK, "QueryInterface failed, hr %#lx.\n", hr);
        if (FAILED(hr)) continue;

        value = 0xdeadbeef;
        hr = IPropertyValue_GetInt64(property, &value);
        ok(hr == S_OK, "GetInt64(%ld) failed, hr %#lx.\n", inputs[i], hr);
        if (SUCCEEDED(hr))
            ok(value == inputs[i], "Got %s for %ld.\n", wine_dbgstr_longlong(value), inputs[i]);
        hr = IPropertyValue_get_Type(property, &type);
        ok(hr == S_OK && type == PropertyType_Int32, "Type changed to %u, hr %#lx.\n", type, hr);
        hr = IPropertyValue_GetInt64(property, NULL);
        ok(hr == E_POINTER, "Got hr %#lx.\n", hr);
        IPropertyValue_Release(property);
    }
}

static void test_single_widening(IPropertyValueStatics *statics)
{
    static const FLOAT inputs[] = {0.0f, -1.5f, 42.25f};
    static const DOUBLE expected[] = {0.0, -1.5, 42.25};
    IInspectable *inspectable;
    IPropertyValue *property;
    PropertyType type;
    unsigned int i;
    DOUBLE value;
    boolean boolean_value;
    HRESULT hr;

    for (i = 0; i < ARRAY_SIZE(inputs); ++i)
    {
        hr = IPropertyValueStatics_CreateSingle(statics, inputs[i], &inspectable);
        ok(hr == S_OK, "CreateSingle failed, hr %#lx.\n", hr);
        if (FAILED(hr)) continue;
        hr = IInspectable_QueryInterface(inspectable, &IID_IPropertyValue, (void **)&property);
        IInspectable_Release(inspectable);
        ok(hr == S_OK, "QueryInterface failed, hr %#lx.\n", hr);
        if (FAILED(hr)) continue;

        value = 123.0;
        hr = IPropertyValue_GetDouble(property, &value);
        ok(hr == S_OK, "GetDouble(%g) failed, hr %#lx.\n", inputs[i], hr);
        if (SUCCEEDED(hr))
            ok(value == expected[i], "Got %.17g, expected %.17g.\n", value, expected[i]);
        hr = IPropertyValue_get_Type(property, &type);
        ok(hr == S_OK && type == PropertyType_Single, "Type changed to %u, hr %#lx.\n", type, hr);
        hr = IPropertyValue_GetDouble(property, NULL);
        ok(hr == E_POINTER, "Got hr %#lx.\n", hr);
        hr = IPropertyValue_GetBoolean(property, &boolean_value);
        ok(hr == TYPE_E_TYPEMISMATCH, "GetBoolean returned hr %#lx.\n", hr);
        IPropertyValue_Release(property);
    }
}

START_TEST(numeric)
{
    static const WCHAR name[] = L"Windows.Foundation.PropertyValue";
    IPropertyValueStatics *statics;
    HSTRING class_name;
    HRESULT hr;

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "RoInitialize failed, hr %#lx.\n", hr);
    hr = WindowsCreateString(name, ARRAY_SIZE(name) - 1, &class_name);
    ok(hr == S_OK, "WindowsCreateString failed, hr %#lx.\n", hr);
    hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&statics);
    WindowsDeleteString(class_name);
    ok(hr == S_OK, "RoGetActivationFactory failed, hr %#lx.\n", hr);
    if (SUCCEEDED(hr))
    {
        test_int32_widening(statics);
        test_single_widening(statics);
        IPropertyValueStatics_Release(statics);
    }
    RoUninitialize();
}
