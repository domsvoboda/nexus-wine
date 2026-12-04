/*
 * Copyright 2021 Paul Gofman for CodeWeavers
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 *
 */

#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "gamingtcui.h"

#include "wine/debug.h"
#include "wine/list.h"
#include "gamingtcui_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(gamingtcui);

struct ui_completion
{
    struct list entry;
    GameUICompletionRoutine routine;
    void *context;
    HRESULT result;
};
static SRWLOCK completion_lock = SRWLOCK_INIT;
static struct list completions = LIST_INIT(completions);

HRESULT queue_game_ui_completion(GameUICompletionRoutine routine, void *context, HRESULT result)
{
    struct ui_completion *completion;
    if (!(completion = HeapAlloc(GetProcessHeap(), 0, sizeof(*completion)))) return E_OUTOFMEMORY;
    completion->routine = routine;
    completion->context = context;
    completion->result = result;
    AcquireSRWLockExclusive(&completion_lock);
    list_add_tail(&completions, &completion->entry);
    ReleaseSRWLockExclusive(&completion_lock);
    TRACE("queued completion, thread %lu.\n", GetCurrentThreadId());
    return S_OK;
}

HRESULT WINAPI ProcessPendingGameUI(BOOL wait_for_completion)
{
    struct ui_completion *completion;
    struct list *entry;
    TRACE("wait_for_completion %d.\n", wait_for_completion);
    /* Granted privilege checks have no outstanding resolution UI. Both modes
     * dispatch their ready completions here; denied grants remain unsupported. */
    for (;;)
    {
        AcquireSRWLockExclusive(&completion_lock);
        entry = list_head(&completions);
        if (entry) list_remove(entry);
        ReleaseSRWLockExclusive(&completion_lock);
        if (!entry) break;
        completion = LIST_ENTRY(entry, struct ui_completion, entry);
        TRACE("dispatching completion, thread %lu.\n", GetCurrentThreadId());
        completion->routine(completion->result, completion->context);
        HeapFree(GetProcessHeap(), 0, completion);
    }
    return S_OK;
}

HRESULT WINAPI ShowPlayerPickerUI(HSTRING prompt_display_text, const HSTRING *xuids, size_t xuid_count,
        const HSTRING *preselected_xuids, size_t preselected_xuid_count, size_t min_selection_count,
        size_t max_selection_count, PlayerPickerUICompletionRoutine completion_routine, void *context)
{
    FIXME("prompt_display_text %p, xuids %p, xuid_count %Iu, preselected_xuids %p, preselected_xuid_count %Iu,"
            " min_selection_count %Iu, max_selection_count %Iu, completion_routine %p, context %p semi-stub.\n",
            prompt_display_text, xuids, xuid_count, preselected_xuids, preselected_xuid_count,
            min_selection_count, max_selection_count, completion_routine, context);

    if (completion_routine)
        completion_routine(S_OK, context, preselected_xuids, preselected_xuid_count);

    return S_OK;
}

HRESULT WINAPI ShowProfileCardUI(HSTRING target_user_xuid, GameUICompletionRoutine completion_routine, void *context)
{
    FIXME("target_user_xuid %p, completion_routine %p, context %p stub.\n",
            target_user_xuid, completion_routine, context);

    if (completion_routine)
        completion_routine(S_OK, context);

    return S_OK;
}
