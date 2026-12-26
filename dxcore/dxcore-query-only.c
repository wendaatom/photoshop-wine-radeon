/*
 * Copyright (C) 2023 Mohamad Al-Jaf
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
 */

#include <stdarg.h>

#define COBJMACROS
#include "initguid.h"
#include "/usr/include/wine/windows/dxcore.h"
#include "dxgi1_4.h"
#include "d3d11.h"
#include "d3d12.h"
#include "wine/wined3d.h"

#include <stdio.h>
#define TRACE(...) ((void)0)
#define FIXME(...) ((void)0)

struct dxcore_adapter
{
    IDXCoreAdapter IDXCoreAdapter_iface;
    LONG refcount;

    struct wined3d_adapter_identifier identifier;
    char driver_description[128];
    BOOL matched_radeon, has_d3d11, has_d3d12, has_core_compute;
    IDXGIFactory1 *dxgi_factory;
    IDXGIAdapter3 *dxgi_budget;
    UINT64 dedicated_system_memory;
};

static inline struct dxcore_adapter *impl_from_IDXCoreAdapter(IDXCoreAdapter *iface)
{
    return CONTAINING_RECORD(iface, struct dxcore_adapter, IDXCoreAdapter_iface);
}

static HRESULT STDMETHODCALLTYPE dxcore_adapter_QueryInterface(IDXCoreAdapter *iface, REFIID riid, void **out)
{
    struct dxcore_adapter *adapter = impl_from_IDXCoreAdapter(iface);

    TRACE("iface %p, riid %s, out %p.\n", iface, debugstr_guid(riid), out);

    if (IsEqualGUID(riid, &IID_IDXCoreAdapter)
            || IsEqualGUID(riid, &IID_IUnknown))
    {
        *out = &adapter->IDXCoreAdapter_iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(riid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE dxcore_adapter_AddRef(IDXCoreAdapter *iface)
{
    struct dxcore_adapter *adapter = impl_from_IDXCoreAdapter(iface);
    ULONG refcount = InterlockedIncrement(&adapter->refcount);

    TRACE("%p increasing refcount to %lu.\n", iface, refcount);

    return refcount;
}

static ULONG STDMETHODCALLTYPE dxcore_adapter_Release(IDXCoreAdapter *iface)
{
    struct dxcore_adapter *adapter = impl_from_IDXCoreAdapter(iface);
    ULONG refcount = InterlockedDecrement(&adapter->refcount);

    TRACE("%p decreasing refcount to %lu.\n", iface, refcount);

    if (!refcount)
    {
        if (adapter->dxgi_budget) IDXGIAdapter3_Release(adapter->dxgi_budget);
        if (adapter->dxgi_factory) IDXGIFactory1_Release(adapter->dxgi_factory);
        free(adapter);
    }

    return refcount;
}

static BOOL STDMETHODCALLTYPE dxcore_adapter_IsValid(IDXCoreAdapter *iface)
{
    struct dxcore_adapter *adapter = impl_from_IDXCoreAdapter(iface);
    return adapter->dxgi_factory && IDXGIFactory1_IsCurrent(adapter->dxgi_factory);
}

static BOOL STDMETHODCALLTYPE dxcore_adapter_IsAttributeSupported(IDXCoreAdapter *iface, REFGUID attribute)
{
    struct dxcore_adapter *adapter = impl_from_IDXCoreAdapter(iface);
    if (!adapter->matched_radeon) return FALSE;
    if (IsEqualGUID(attribute, &DXCORE_ADAPTER_ATTRIBUTE_D3D11_GRAPHICS)) return adapter->has_d3d11;
    if (IsEqualGUID(attribute, &DXCORE_ADAPTER_ATTRIBUTE_D3D12_GRAPHICS)) return adapter->has_d3d12;
    if (IsEqualGUID(attribute, &DXCORE_ADAPTER_ATTRIBUTE_D3D12_CORE_COMPUTE)) return adapter->has_core_compute;
    return FALSE;
}

static BOOL STDMETHODCALLTYPE dxcore_adapter_IsPropertySupported(IDXCoreAdapter *iface, DXCoreAdapterProperty property)
{
    struct dxcore_adapter *adapter = impl_from_IDXCoreAdapter(iface);
    if (!adapter->matched_radeon) return FALSE;
    switch (property)
    {
        case InstanceLuid: case DriverVersion: case DriverDescription: case HardwareID:
        case DedicatedAdapterMemory: case DedicatedSystemMemory: case SharedSystemMemory:
        case IsHardware: case IsIntegrated: case IsDetachable: return TRUE;
        default: return FALSE;
    }
}

static HRESULT dxcore_adapter_get_property_size(struct dxcore_adapter *adapter,
        DXCoreAdapterProperty property, size_t *size)
{
    static const size_t property_sizes[] =
    {
        [InstanceLuid] = sizeof(LUID),
        [DriverVersion] = sizeof(LARGE_INTEGER),
        [HardwareID] = sizeof(DXCoreHardwareID),
        [DedicatedAdapterMemory] = sizeof(UINT64),
        [DedicatedSystemMemory] = sizeof(UINT64),
        [SharedSystemMemory] = sizeof(UINT64),
        [IsHardware] = sizeof(BYTE),
        [IsIntegrated] = sizeof(BYTE),
        [IsDetachable] = sizeof(BYTE),
    };

    switch (property)
    {
        case InstanceLuid:
        case DriverVersion:
        case HardwareID:
        case DedicatedAdapterMemory:
        case DedicatedSystemMemory:
        case SharedSystemMemory:
        case IsIntegrated:
        case IsDetachable:
            if (!adapter->matched_radeon) return DXGI_ERROR_INVALID_CALL;
            *size = property_sizes[property];
            return S_OK;
        case IsHardware:
            *size = property_sizes[property];
            return S_OK;
        case DriverDescription:
            *size = strlen(adapter->driver_description) + 1;
            return S_OK;

        default:
            FIXME("Property %u not implemented.\n", property);
            return DXGI_ERROR_INVALID_CALL;
    }
}

static HRESULT STDMETHODCALLTYPE dxcore_adapter_GetProperty(IDXCoreAdapter *iface, DXCoreAdapterProperty property,
        size_t buffer_size, void *buffer)
{
    struct dxcore_adapter *adapter = impl_from_IDXCoreAdapter(iface);
    size_t size;
    HRESULT hr;

    TRACE("iface %p, property %u, buffer_size %Iu, buffer %p\n", iface, property, buffer_size, buffer);

    if (!buffer)
        return E_POINTER;

    if (FAILED(hr = dxcore_adapter_get_property_size(adapter, property, &size)))
        return hr;

    if (property == DriverDescription && buffer && buffer_size)
        *(char *)buffer = 0;

    if (buffer_size < size)
        return E_INVALIDARG;

    switch (property)
    {
        case InstanceLuid:
            *(LUID *)buffer = adapter->identifier.adapter_luid;
            break;

        case DriverVersion:
        {
            *(LARGE_INTEGER *)buffer = adapter->identifier.driver_version;
            break;
        }

        case HardwareID:
        {
            struct DXCoreHardwareID *hardware_id = buffer;

            hardware_id->vendorID = adapter->identifier.vendor_id;
            hardware_id->deviceID = adapter->identifier.device_id;
            hardware_id->subSysID = adapter->identifier.subsystem_id;
            hardware_id->revision = adapter->identifier.revision;
            break;
        }

        case DedicatedAdapterMemory:
            *(UINT64 *)buffer = adapter->identifier.video_memory;
            break;

        case DedicatedSystemMemory:
            *(UINT64 *)buffer = adapter->dedicated_system_memory;
            break;

        case SharedSystemMemory:
            *(UINT64 *)buffer = adapter->identifier.shared_system_memory;
            break;

        case IsHardware:
            *(BYTE *)buffer = adapter->matched_radeon;
            break;

        case IsIntegrated:
        case IsDetachable:
            /* This experimental build only does this for the positively matched
             * physical PCI RX 6950 XT in the test workstation. */
            *(BYTE *)buffer = 0;
            break;

        case DriverDescription:
        {
            memcpy(buffer, adapter->identifier.description, size);
            break;
        }

        default:
            break;
    }

    return S_OK;
}

static HRESULT STDMETHODCALLTYPE dxcore_adapter_GetPropertySize(IDXCoreAdapter *iface, DXCoreAdapterProperty property,
        size_t *buffer_size)
{
    struct dxcore_adapter *adapter = impl_from_IDXCoreAdapter(iface);

    TRACE("iface %p, property %u, buffer_size %p.\n", iface, property, buffer_size);

    if (!buffer_size)
        return E_POINTER;

    return dxcore_adapter_get_property_size(adapter, property, buffer_size);
}

static BOOL STDMETHODCALLTYPE dxcore_adapter_IsQueryStateSupported(IDXCoreAdapter *iface, DXCoreAdapterState property)
{
    struct dxcore_adapter *adapter = impl_from_IDXCoreAdapter(iface);
    return property == AdapterMemoryBudget && adapter->dxgi_budget && dxcore_adapter_IsValid(iface);
}

static HRESULT STDMETHODCALLTYPE dxcore_adapter_QueryState(IDXCoreAdapter *iface, DXCoreAdapterState state, size_t state_details_size,
        const void *state_details, size_t buffer_size, void *buffer)
{
    struct dxcore_adapter *adapter = impl_from_IDXCoreAdapter(iface);
    const DXCoreAdapterMemoryBudgetNodeSegmentGroup *in = state_details;
    DXCoreAdapterMemoryBudget *out = buffer;
    DXGI_QUERY_VIDEO_MEMORY_INFO info;
    DXGI_MEMORY_SEGMENT_GROUP group;
    HRESULT hr;

    if (state != AdapterMemoryBudget || !adapter->dxgi_budget) return E_NOTIMPL;
    if (!dxcore_adapter_IsValid(iface)) return DXGI_ERROR_DEVICE_REMOVED;
    if (!in || !out) return E_POINTER;
    if (state_details_size < sizeof(*in) || buffer_size < sizeof(*out)) return E_INVALIDARG;
    if (in->segmentGroup == Local) group = DXGI_MEMORY_SEGMENT_GROUP_LOCAL;
    else if (in->segmentGroup == NonLocal) group = DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL;
    else return E_INVALIDARG;
    if (FAILED(hr = IDXGIAdapter3_QueryVideoMemoryInfo(adapter->dxgi_budget, in->nodeIndex, group, &info))) return hr;
    out->budget = info.Budget;
    out->currentUsage = info.CurrentUsage;
    out->availableForReservation = info.AvailableForReservation;
    out->currentReservation = info.CurrentReservation;
    if (getenv("WCR_TRACE_GPU"))
        fprintf(stderr,"WCR DXCore memory node=%u group=%u budget=%llu usage=%llu\n",in->nodeIndex, (unsigned)group,
                (unsigned long long)info.Budget, (unsigned long long)info.CurrentUsage);
    return S_OK;
}

static BOOL STDMETHODCALLTYPE dxcore_adapter_IsSetStateSupported(IDXCoreAdapter *iface, DXCoreAdapterState property)
{
    FIXME("iface %p, property %u stub!\n", iface, property);
    return FALSE;
}

static HRESULT STDMETHODCALLTYPE dxcore_adapter_SetState(IDXCoreAdapter *iface, DXCoreAdapterState state, size_t state_details_size,
        const void *state_details, size_t buffer_size, const void *buffer)
{
    FIXME("iface %p, state %u, state_details_size %Iu, state_details %p, buffer_size %Iu, buffer %p stub!\n",
            iface, state, state_details_size, state_details, buffer_size, buffer);
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE dxcore_adapter_GetFactory(IDXCoreAdapter *iface, REFIID riid, void **out)
{
    FIXME("iface %p, riid %s, out %p stub!\n", iface, debugstr_guid(riid), out);
    return E_NOTIMPL;
}

static const struct IDXCoreAdapterVtbl dxcore_adapter_vtbl =
{
    /* IUnknown methods */
    dxcore_adapter_QueryInterface,
    dxcore_adapter_AddRef,
    dxcore_adapter_Release,
    /* IDXCoreAdapter methods */
    dxcore_adapter_IsValid,
    dxcore_adapter_IsAttributeSupported,
    dxcore_adapter_IsPropertySupported,
    dxcore_adapter_GetProperty,
    dxcore_adapter_GetPropertySize,
    dxcore_adapter_IsQueryStateSupported,
    dxcore_adapter_QueryState,
    dxcore_adapter_IsSetStateSupported,
    dxcore_adapter_SetState,
    dxcore_adapter_GetFactory,
};

struct dxcore_adapter_list
{
    IDXCoreAdapterList IDXCoreAdapterList_iface;
    LONG refcount;

    struct dxcore_adapter **adapters;
    uint32_t adapter_count;
};

static inline struct dxcore_adapter_list *impl_from_IDXCoreAdapterList(IDXCoreAdapterList *iface)
{
    return CONTAINING_RECORD(iface, struct dxcore_adapter_list, IDXCoreAdapterList_iface);
}

static HRESULT STDMETHODCALLTYPE dxcore_adapter_list_QueryInterface(IDXCoreAdapterList *iface, REFIID riid, void **out)
{
    struct dxcore_adapter_list *list = impl_from_IDXCoreAdapterList(iface);

    TRACE("iface %p, riid %s, out %p.\n", iface, debugstr_guid(riid), out);

    if (IsEqualGUID(riid, &IID_IDXCoreAdapterList)
            || IsEqualGUID(riid, &IID_IUnknown))
    {
        *out = &list->IDXCoreAdapterList_iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(riid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE dxcore_adapter_list_AddRef(IDXCoreAdapterList *iface)
{
    struct dxcore_adapter_list *list = impl_from_IDXCoreAdapterList(iface);
    ULONG refcount = InterlockedIncrement(&list->refcount);

    TRACE("%p increasing refcount to %lu.\n", iface, refcount);

    return refcount;
}

static ULONG STDMETHODCALLTYPE dxcore_adapter_list_Release(IDXCoreAdapterList *iface)
{
    struct dxcore_adapter_list *list = impl_from_IDXCoreAdapterList(iface);
    ULONG refcount = InterlockedDecrement(&list->refcount);

    TRACE("%p decreasing refcount to %lu.\n", iface, refcount);

    if (!refcount)
    {
        for (UINT i = 0; i < list->adapter_count; i++)
        {
            if (list->adapters[i])
                IDXCoreAdapter_Release(&list->adapters[i]->IDXCoreAdapter_iface);
        }
        free(list->adapters);
        free(list);
    }
    return refcount;
}

static HRESULT STDMETHODCALLTYPE dxcore_adapter_list_GetAdapter(IDXCoreAdapterList *iface, uint32_t index,
        REFIID riid, void **out)
{
    struct dxcore_adapter_list *list = impl_from_IDXCoreAdapterList(iface);
    IDXCoreAdapter *adapter;

    TRACE("iface %p, index %u, riid %s, out %p\n", iface, index, debugstr_guid(riid), out);

    if (!out)
        return E_POINTER;

    if (index >= list->adapter_count)
    {
        *out = NULL;
        return E_INVALIDARG;
    }

    adapter = &list->adapters[index]->IDXCoreAdapter_iface;
    TRACE("returning IDXCoreAdapter %p for index %u.\n", adapter, index);
    return IDXCoreAdapter_QueryInterface(adapter, riid, out);
}

static uint32_t STDMETHODCALLTYPE dxcore_adapter_list_GetAdapterCount(IDXCoreAdapterList *iface)
{
    struct dxcore_adapter_list *list = impl_from_IDXCoreAdapterList(iface);

    TRACE("iface %p\n", iface);

    return list->adapter_count;
}

static BOOL STDMETHODCALLTYPE dxcore_adapter_list_IsStale(IDXCoreAdapterList *iface)
{
    FIXME("iface %p stub!\n", iface);
    return FALSE;
}

static HRESULT STDMETHODCALLTYPE dxcore_adapter_list_GetFactory(IDXCoreAdapterList *iface, REFIID riid, void **out)
{
    FIXME("iface %p, riid %s, out %p stub!\n", iface, debugstr_guid(riid), out);
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE dxcore_adapter_list_Sort(IDXCoreAdapterList *iface, uint32_t num_preferences,
        const DXCoreAdapterPreference *preferences)
{
    FIXME("iface %p, num_preferences %u, preferences %p stub!\n", iface, num_preferences, preferences);
    return E_NOTIMPL;
}

static BOOL STDMETHODCALLTYPE dxcore_adapter_list_IsAdapterPreferenceSupported(IDXCoreAdapterList *iface,
        DXCoreAdapterPreference preference)
{
    FIXME("iface %p, preference %u stub!\n", iface, preference);
    return FALSE;
}

static const struct IDXCoreAdapterListVtbl dxcore_adapter_list_vtbl =
{
    /* IUnknown methods */
    dxcore_adapter_list_QueryInterface,
    dxcore_adapter_list_AddRef,
    dxcore_adapter_list_Release,
    /* IDXCoreAdapterList methods */
    dxcore_adapter_list_GetAdapter,
    dxcore_adapter_list_GetAdapterCount,
    dxcore_adapter_list_IsStale,
    dxcore_adapter_list_GetFactory,
    dxcore_adapter_list_Sort,
    dxcore_adapter_list_IsAdapterPreferenceSupported,
};

struct dxcore_adapter_factory
{
    IDXCoreAdapterFactory IDXCoreAdapterFactory_iface;
    LONG refcount;
};

static inline struct dxcore_adapter_factory *impl_from_IDXCoreAdapterFactory(IDXCoreAdapterFactory *iface)
{
    return CONTAINING_RECORD(iface, struct dxcore_adapter_factory, IDXCoreAdapterFactory_iface);
}

static HRESULT STDMETHODCALLTYPE dxcore_adapter_factory_QueryInterface(IDXCoreAdapterFactory *iface, REFIID riid, void **out)
{
    struct dxcore_adapter_factory *factory = impl_from_IDXCoreAdapterFactory(iface);

    TRACE("iface %p, riid %s, out %p.\n", iface, debugstr_guid(riid), out);

    if (IsEqualGUID(riid, &IID_IDXCoreAdapterFactory)
            || IsEqualGUID(riid, &IID_IUnknown))
    {
        *out = &factory->IDXCoreAdapterFactory_iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(riid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE dxcore_adapter_factory_AddRef(IDXCoreAdapterFactory *iface)
{
    struct dxcore_adapter_factory *factory = impl_from_IDXCoreAdapterFactory(iface);
    ULONG refcount = InterlockedIncrement(&factory->refcount);

    TRACE("%p increasing refcount to %lu.\n", iface, refcount);

    return refcount;
}

static ULONG STDMETHODCALLTYPE dxcore_adapter_factory_Release(IDXCoreAdapterFactory *iface)
{
    struct dxcore_adapter_factory *factory = impl_from_IDXCoreAdapterFactory(iface);
    ULONG refcount = InterlockedDecrement(&factory->refcount);

    TRACE("%p decreasing refcount to %lu.\n", iface, refcount);

    return refcount;
}

/* Read the real device properties only after matching the operating-system
 * adapter LUID. Do not select by position, invent memory, or claim D3D support
 * without creating an actual device. */
static void read_matching_dxgi(struct dxcore_adapter *out)
{
    IDXGIFactory1 *f = NULL;
    IDXGIAdapter1 *a = NULL;
    ID3D11Device *d11 = NULL;
    IDXCoreAdapter *unused = NULL;
    DXGI_ADAPTER_DESC1 d;
    unsigned i;
    const D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
    (void)unused;
    if (FAILED(CreateDXGIFactory1(&IID_IDXGIFactory1, (void **)&f))) return;
    for (i = 0; IDXGIFactory1_EnumAdapters1(f, i, &a) == S_OK; i++)
    {
        if (SUCCEEDED(IDXGIAdapter1_GetDesc1(a, &d)) &&
                d.AdapterLuid.LowPart == out->identifier.adapter_luid.LowPart &&
                d.AdapterLuid.HighPart == out->identifier.adapter_luid.HighPart &&
                d.VendorId == 0x1002 && d.DeviceId == 0x73a5 &&
                !(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE))
        {
            if (SUCCEEDED(D3D11CreateDevice((IDXGIAdapter *)a, D3D_DRIVER_TYPE_UNKNOWN,
                    NULL, 0, &level, 1, D3D11_SDK_VERSION, &d11, NULL, NULL)))
            {
                out->has_d3d11 = TRUE;
                ID3D11Device_Release(d11);
            }
            if (SUCCEEDED(D3D12CreateDevice((IUnknown *)a, D3D_FEATURE_LEVEL_12_0,
                    &IID_ID3D12Device, NULL)))
                out->has_d3d12 = TRUE;
            if (SUCCEEDED(D3D12CreateDevice((IUnknown *)a, (D3D_FEATURE_LEVEL)0x1000,
                    &IID_ID3D12Device, NULL)))
                out->has_core_compute = TRUE;
            out->matched_radeon = TRUE;
            out->dxgi_factory = f;
            IDXGIFactory1_AddRef(f);
            IDXGIAdapter1_QueryInterface(a, &IID_IDXGIAdapter3, (void **)&out->dxgi_budget);
            out->dedicated_system_memory = d.DedicatedSystemMemory;
            out->identifier.vendor_id = d.VendorId;
            out->identifier.device_id = d.DeviceId;
            out->identifier.subsystem_id = d.SubSysId;
            out->identifier.revision = d.Revision;
            out->identifier.video_memory = d.DedicatedVideoMemory;
            out->identifier.shared_system_memory = d.SharedSystemMemory;
            WideCharToMultiByte(CP_UTF8, 0, d.Description, -1,
                    out->driver_description, sizeof(out->driver_description), NULL, NULL);
            IDXGIAdapter1_Release(a);
            break;
        }
        IDXGIAdapter1_Release(a);
    }
    IDXGIFactory1_Release(f);
}

static HRESULT dxcore_adapter_create(const struct wined3d_adapter *wined3d_adapter,
        struct dxcore_adapter **ret_adapter)
{
    struct dxcore_adapter *adapter;
    HRESULT hr;

    if (!(adapter = calloc(1, sizeof(*adapter))))
        return E_OUTOFMEMORY;

    adapter->IDXCoreAdapter_iface.lpVtbl = &dxcore_adapter_vtbl;
    adapter->refcount = 1;

    adapter->identifier.description_size = sizeof(adapter->driver_description);
    adapter->identifier.description = adapter->driver_description;
    if (FAILED(hr = wined3d_adapter_get_identifier(wined3d_adapter, 0, &adapter->identifier)))
    {
        free(adapter);
        return hr;
    }

    read_matching_dxgi(adapter);
    TRACE("Created adapter %p.\n", adapter);
    *ret_adapter = adapter;
    return S_OK;
}

static HRESULT get_adapters(struct dxcore_adapter_list *list)
{
    struct wined3d *wined3d = wined3d_create(0);
    HRESULT hr = S_OK;

    if (!wined3d)
        return E_FAIL;

    if (!(list->adapter_count = wined3d_get_adapter_count(wined3d)))
        goto done;

    if (!(list->adapters = calloc(list->adapter_count, sizeof(*list->adapters))))
    {
        hr = E_OUTOFMEMORY;
        goto done;
    }

    for (UINT i = 0; i < list->adapter_count; i++)
    {
        if (FAILED(hr = dxcore_adapter_create(wined3d_get_adapter(wined3d, i), &list->adapters[i])))
            goto done;
    }

done:
    wined3d_decref(wined3d);
    return hr;
}

static HRESULT STDMETHODCALLTYPE dxcore_adapter_factory_CreateAdapterList(IDXCoreAdapterFactory *iface, uint32_t num_attributes,
        const GUID *filter_attributes, REFIID riid, void **out)
{
    struct dxcore_adapter_list *list;
    HRESULT hr;

    FIXME("iface %p, num_attributes %u, filter_attributes %p, riid %s, out %p semi-stub!\n", iface, num_attributes, filter_attributes,
            debugstr_guid(riid), out);

    if (!out)
        return E_POINTER;

    *out = NULL;

    if (!num_attributes || !filter_attributes)
        return E_INVALIDARG;

    if (!(list = calloc(1, sizeof(*list))))
        return E_OUTOFMEMORY;

    list->IDXCoreAdapterList_iface.lpVtbl = &dxcore_adapter_list_vtbl;
    list->refcount = 1;
    if (FAILED(hr = get_adapters(list)))
    {
        IDXCoreAdapterList_Release(&list->IDXCoreAdapterList_iface);
        return hr;
    }

    hr = IDXCoreAdapterList_QueryInterface(&list->IDXCoreAdapterList_iface, riid, out);
    IDXCoreAdapterList_Release(&list->IDXCoreAdapterList_iface);
    TRACE("created IDXCoreAdapterList %p.\n", *out);
    return hr;
}

static HRESULT STDMETHODCALLTYPE dxcore_adapter_factory_GetAdapterByLuid(IDXCoreAdapterFactory *iface, REFLUID adapter_luid,
        REFIID riid, void **out)
{
    struct dxcore_adapter *adapter;
    struct wined3d *wined3d;
    uint32_t count;
    HRESULT hr;

    TRACE("iface %p, adapter_luid %p, riid %s, out %p.\n", iface, adapter_luid, debugstr_guid(riid), out);

    if (!(wined3d = wined3d_create(0)))
        return E_FAIL;

    count = wined3d_get_adapter_count(wined3d);
    for (uint32_t i = 0; i < count; ++i)
    {
        struct wined3d_adapter_identifier adapter_id = {0};
        struct wined3d_adapter *wined3d_adapter;

        wined3d_adapter = wined3d_get_adapter(wined3d, i);
        wined3d_adapter_get_identifier(wined3d_adapter, 0, &adapter_id);

        if (!memcmp(adapter_luid, &adapter_id.adapter_luid, sizeof(LUID)))
        {
            hr = dxcore_adapter_create(wined3d_adapter, &adapter);
            wined3d_decref(wined3d);

            if (SUCCEEDED(hr))
            {
                hr = IDXCoreAdapter_QueryInterface(&adapter->IDXCoreAdapter_iface, riid, out);
                IDXCoreAdapter_Release(&adapter->IDXCoreAdapter_iface);
            }
            return hr;
        }
    }

    wined3d_decref(wined3d);
    return E_INVALIDARG;
}

static BOOL STDMETHODCALLTYPE dxcore_adapter_factory_IsNotificationTypeSupported(IDXCoreAdapterFactory *iface, DXCoreNotificationType type)
{
    FIXME("iface %p, type %u stub!\n", iface, type);
    return FALSE;
}

static HRESULT STDMETHODCALLTYPE dxcore_adapter_factory_RegisterEventNotification(IDXCoreAdapterFactory *iface, IUnknown *dxcore_object,
        DXCoreNotificationType type, PFN_DXCORE_NOTIFICATION_CALLBACK callback, void *callback_context, uint32_t *event_cookie)
{
    FIXME("iface %p, dxcore_object %p, type %u, callback %p, callback_context %p, event_cookie %p stub!\n", iface, dxcore_object, type, callback,
            callback_context, event_cookie);
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE dxcore_adapter_factory_UnregisterEventNotification(IDXCoreAdapterFactory *iface, uint32_t event_cookie)
{
    FIXME("iface %p, event_cookie %u stub!\n", iface, event_cookie);
    return E_NOTIMPL;
}

static const struct IDXCoreAdapterFactoryVtbl dxcore_adapter_factory_vtbl =
{
    /* IUnknown methods */
    dxcore_adapter_factory_QueryInterface,
    dxcore_adapter_factory_AddRef,
    dxcore_adapter_factory_Release,
    /* IDXCoreAdapterFactory methods */
    dxcore_adapter_factory_CreateAdapterList,
    dxcore_adapter_factory_GetAdapterByLuid,
    dxcore_adapter_factory_IsNotificationTypeSupported,
    dxcore_adapter_factory_RegisterEventNotification,
    dxcore_adapter_factory_UnregisterEventNotification,
};

static struct dxcore_adapter_factory dxcore_adapter_factory = {
    .IDXCoreAdapterFactory_iface.lpVtbl = &dxcore_adapter_factory_vtbl,
    .refcount = 0
};

HRESULT STDMETHODCALLTYPE DXCoreCreateAdapterFactory(REFIID riid, void **out)
{
    HRESULT hr;

    TRACE("riid %s, out %p\n", debugstr_guid(riid), out);

    if (!out)
        return E_POINTER;

    hr = IDXCoreAdapterFactory_QueryInterface(&dxcore_adapter_factory.IDXCoreAdapterFactory_iface, riid, out);
    if (SUCCEEDED(hr))
        TRACE("returning factory %p\n", *out);

    return hr;
}
