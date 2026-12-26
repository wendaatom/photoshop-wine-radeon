#define COBJMACROS
#define INITGUID
#include <windows.h>
#include "/usr/include/wine/windows/dxcore.h"
#include <dxgi1_4.h>
#include <stdio.h>
int main(void){
 IDXGIFactory1 *f=NULL; IDXGIAdapter1 *a=NULL; IDXGIAdapter3 *a3=NULL;
 DXGI_ADAPTER_DESC1 d; DXGI_QUERY_VIDEO_MEMORY_INFO gi={0};
 IDXCoreAdapterFactory *cf=NULL; IDXCoreAdapter *ca=NULL;
 HRESULT h=CreateDXGIFactory1(&IID_IDXGIFactory1,(void**)&f);
 if(FAILED(h))return 1;
 int saw=0;
 for(UINT n=0;IDXGIFactory1_EnumAdapters1(f,n,&a)==S_OK;n++){
  if(SUCCEEDED(IDXGIAdapter1_GetDesc1(a,&d)) && d.VendorId==0x1002 && d.DeviceId==0x73a5){saw=1;break;}
  IDXGIAdapter1_Release(a);
 }
 if(!saw || FAILED(IDXGIAdapter1_QueryInterface(a,&IID_IDXGIAdapter3,(void**)&a3)))return 2;
 h=IDXGIAdapter3_QueryVideoMemoryInfo(a3,0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&gi);
 printf("DXGI %04x:%04x dedicated=%llu MiB budget=%llu MiB hr=%08lx\n",d.VendorId,d.DeviceId,(unsigned long long)d.DedicatedVideoMemory/1048576,(unsigned long long)gi.Budget/1048576,(unsigned long)h);
 HMODULE dll=LoadLibraryW(L"dxcore.dll");HRESULT (WINAPI *fn)(REFIID,void **)=dll?(void*)GetProcAddress(dll,"DXCoreCreateAdapterFactory"):NULL;
 if(!fn)return 3;
 wchar_t where[800];GetModuleFileNameW(dll,where,800);printf("Loaded %ls\n",where);
 if(FAILED(fn(&IID_IDXCoreAdapterFactory,(void**)&cf)))return 4;
 if(FAILED(IDXCoreAdapterFactory_GetAdapterByLuid(cf,&d.AdapterLuid,&IID_IDXCoreAdapter,(void**)&ca)))return 5;
 UINT64 v=0; DXCoreHardwareID id={0};
 IDXCoreAdapter_GetProperty(ca,DedicatedAdapterMemory,sizeof(v),&v);
 IDXCoreAdapter_GetProperty(ca,HardwareID,sizeof(id),&id);
 DXCoreAdapterMemoryBudgetNodeSegmentGroup in={0,Local}; DXCoreAdapterMemoryBudget out={0};
 h=IDXCoreAdapter_QueryState(ca,AdapterMemoryBudget,sizeof(in),&in,sizeof(out),&out);
 printf("DXCore %04x:%04x valid=%d dedicated=%llu MiB budgetSupported=%d budget=%llu MiB hr=%08lx\n",id.vendorID,id.deviceID,IDXCoreAdapter_IsValid(ca),(unsigned long long)v/1048576,IDXCoreAdapter_IsQueryStateSupported(ca,AdapterMemoryBudget),(unsigned long long)out.budget/1048576,(unsigned long)h);
 if(FAILED(h))return 6;
 in.segmentGroup=99;
 h=IDXCoreAdapter_QueryState(ca,AdapterMemoryBudget,sizeof(in),&in,sizeof(out),&out);
 printf("Invalid segment returns %08lx\n",(unsigned long)h);
 return h==E_INVALIDARG && v==d.DedicatedVideoMemory && out.budget && id.vendorID==d.VendorId && id.deviceID==d.DeviceId?0:7;
}
