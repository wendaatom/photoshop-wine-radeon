#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <d2d1_2.h>
#include <cstdio>
#define CHECK(n,x) do{HRESULT hr=(x); printf("%s %08lx\n",n,(unsigned long)hr); if(FAILED(hr))return __LINE__;}while(0)
int main(){
 ID3D11Device *d3d=nullptr;
 IDXGIDevice *dxgi=nullptr;
 ID2D1Factory1 *f=nullptr;
 ID2D1Device *dev=nullptr;
 ID2D1DeviceContext *ctx=nullptr;
 ID2D1DeviceContext1 *ctx1=nullptr;
 ID2D1Bitmap1 *target=nullptr,*read=nullptr;
 ID2D1RectangleGeometry *geom=nullptr;
 ID2D1GeometryRealization *real=nullptr;
 ID2D1SolidColorBrush *brush=nullptr;
 CHECK("D3D11",D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&d3d,nullptr,nullptr));
 CHECK("DXGI",d3d->QueryInterface(__uuidof(IDXGIDevice),(void**)&dxgi));
 CHECK("Factory",D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,__uuidof(ID2D1Factory1),nullptr,(void**)&f));
 CHECK("D2D device",f->CreateDevice(dxgi,&dev));
 CHECK("Context",dev->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE,&ctx));
 CHECK("Context1",ctx->QueryInterface(__uuidof(ID2D1DeviceContext1),(void**)&ctx1));
 const auto fmt=D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED);
 auto tgt=D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET,fmt,96,96);
 auto cpu=D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_CPU_READ|D2D1_BITMAP_OPTIONS_CANNOT_DRAW,fmt,96,96);
 CHECK("Target bitmap",ctx->CreateBitmap(D2D1::SizeU(32,32),nullptr,0,tgt,&target));
 CHECK("Read bitmap",ctx->CreateBitmap(D2D1::SizeU(32,32),nullptr,0,cpu,&read));
 CHECK("Rectangle",f->CreateRectangleGeometry(D2D1::RectF(8,8,24,24),&geom));
 CHECK("Realization",ctx1->CreateFilledGeometryRealization(geom,0.25f,&real));
 CHECK("Red brush",ctx->CreateSolidColorBrush(D2D1::ColorF(1,0,0,1),&brush));
 ctx->SetTarget(target);ctx->BeginDraw();ctx->Clear(D2D1::ColorF(0,0,0,1));
 ctx1->DrawGeometryRealization(real,brush);
 CHECK("EndDraw",ctx->EndDraw());
 CHECK("Readback",read->CopyFromBitmap(nullptr,target,nullptr));
 D2D1_MAPPED_RECT map;
 CHECK("Map",read->Map(D2D1_MAP_OPTIONS_READ,&map));
 auto center=map.bits+16*map.pitch+16*4;
 printf("center red=%u green=%u blue=%u; outside red=%u\n",center[2],center[1],center[0],map.bits[2]);
 bool ok=center[2]>240 && center[1]<5 && center[0]<5 && map.bits[2]<5;
 read->Unmap(); return ok?0:80;
}
