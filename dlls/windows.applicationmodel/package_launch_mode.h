/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Process-scoped installation-mode declaration from a validating APPX installer.
 * This describes normal/development installation only. It cannot establish
 * publisher signature, Store origin, entitlement, or dependency registration.
 */
static HRESULT package_launch_development_mode( const WCHAR *root, const WCHAR *full_name, boolean *value )
{
    WCHAR mode[16], package[260], expected[65], actual[65], *declared_root;
    BYTE *manifest = NULL, hash[32];
    BCRYPT_ALG_HANDLE algorithm = NULL;
    DWORD length, size;
    unsigned int i;
    HRESULT hr = HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    static const WCHAR hex[] = L"0123456789abcdef";

    *value = FALSE;
    SetLastError(ERROR_SUCCESS);
    length = GetEnvironmentVariableW(L"WINE_APPX_LAUNCH_MODE", mode, ARRAY_SIZE(mode));
    if (!length && GetLastError() == ERROR_ENVVAR_NOT_FOUND) return E_NOTIMPL;
    if (!length || length >= ARRAY_SIZE(mode) || (wcscmp(mode, L"normal") && wcscmp(mode, L"development"))) return hr;
    length = GetEnvironmentVariableW(L"WINE_APPX_LAUNCH_PACKAGE", package, ARRAY_SIZE(package));
    if (!length || length >= ARRAY_SIZE(package) || wcscmp(package, full_name)) return hr;
    length = GetEnvironmentVariableW(L"WINE_APPX_LAUNCH_MANIFEST_SHA256", expected, ARRAY_SIZE(expected));
    if (length != 64) return hr;
    size = GetEnvironmentVariableW(L"WINE_APPX_LAUNCH_ROOT", NULL, 0);
    if (!size || size > 32768) return hr;
    if (!(declared_root = malloc(size * sizeof(*declared_root)))) return E_OUTOFMEMORY;
    length = GetEnvironmentVariableW(L"WINE_APPX_LAUNCH_ROOT", declared_root, size);
    if (!length || length >= size || !root ||
        (CompareStringOrdinal(root, -1, declared_root, -1, TRUE) != CSTR_EQUAL &&
         !package_deployment_same_manifest(root, declared_root))) goto done;
    if (FAILED(hr = package_deployment_manifest(root, &manifest, &length))) goto done;
    hr = E_FAIL;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, NULL, 0) ||
        BCryptHash(algorithm, NULL, 0, manifest, length, hash, sizeof(hash))) goto done;
    for (i = 0; i < sizeof(hash); ++i)
    {
        actual[2 * i] = hex[hash[i] >> 4];
        actual[2 * i + 1] = hex[hash[i] & 15];
    }
    actual[64] = 0;
    hr = HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    if (wcscmp(expected, actual)) goto done;
    *value = !wcscmp(mode, L"development");
    hr = S_OK;
done:
    if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
    free(manifest);
    free(declared_root);
    return hr;
}
