/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef LEGACY_SAVE_PRIVATE_H
#define LEGACY_SAVE_PRIVATE_H
#define COBJMACROS
#include <stdlib.h>
#include "roapi.h"
#include "winstring.h"
#include "sddl.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Gaming_XboxLive_Storage
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_System
#include "windows.gaming.xboxlive.storage.h"
#include "robuffer.h"
#include "nexus_legacy_gamesave.h"

struct save_runtime { HMODULE module; NexusLegacyGameSaveApiV1 api; };
HRESULT save_runtime_open(struct save_runtime *);
void save_runtime_close(struct save_runtime *);
enum save_value_kind { SAVE_OBJECT, SAVE_UINT32, SAVE_INT64 };
struct save_value { union { IInspectable *object; UINT32 u32; INT64 i64; }; };
typedef HRESULT (*save_work)(void *,struct save_value *);
/* The async operation always takes ownership of context, including failures. */
HRESULT save_async_create(REFIID,enum save_value_kind,save_work,void *,void (*)(void *),void **);
HRESULT save_result_create(REFIID,const WCHAR *,HRESULT,IInspectable *,IInspectable **);
HRESULT save_provider_create_async(IUser *,HSTRING,BOOL,IAsyncOperation_GameSaveProviderGetResult **);
enum save_element_kind { SAVE_STRING, SAVE_INSPECTABLE };
void save_vector_clear(enum save_element_kind,void **,UINT32);
/* Takes ownership of items, including on failure. */
HRESULT save_vector_create(enum save_element_kind,REFIID,REFIID,REFIID,void **,UINT32,void **);
const NexusLegacyGameSaveApiV1 *save_provider_api(IGameSaveProvider *);
void *save_provider_handle(IGameSaveProvider *);
HRESULT save_blob_map_create(HSTRING *,IBuffer **,UINT32,IMapView_HSTRING_IBuffer **);
const NexusLegacyGameSaveApiV1 *save_container_api(IGameSaveContainer *);
void *save_container_handle(IGameSaveContainer *);
HRESULT save_container_read(IGameSaveContainer *,IMapView_HSTRING_IBuffer *,IAsyncOperation_GameSaveOperationResult **);
HRESULT save_container_get(IGameSaveContainer *,IIterable_HSTRING *,IAsyncOperation_GameSaveBlobGetResult **);
HRESULT save_container_submit(IGameSaveContainer *,IMapView_HSTRING_IBuffer *,IIterable_HSTRING *,HSTRING,IAsyncOperation_GameSaveOperationResult **);
HRESULT save_container_create(IGameSaveProvider *,HSTRING,IGameSaveContainer **);
HRESULT save_blob_query_create(IGameSaveContainer *,HSTRING,IGameSaveBlobInfoQuery **);
HRESULT save_container_query_create(IGameSaveProvider *,HSTRING,IGameSaveContainerInfoQuery **);
HRESULT save_blob_info_create(const char *,UINT32,IGameSaveBlobInfo **);
HRESULT save_container_info_create(const char *,const char *,UINT64,INT64,UINT32,IGameSaveContainerInfo **);
#endif
