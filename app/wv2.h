// Minimal hand-declared WebView2 COM interfaces (vtable order matches the official SDK).
#pragma once
#include <windows.h>
#include <unknwn.h>
struct WV_COLOR{BYTE A,R,G,B;};
#define X(n) virtual HRESULT STDMETHODCALLTYPE n()=0;
struct IWVSettings:IUnknown{
 X(a0) virtual HRESULT STDMETHODCALLTYPE put_IsScriptEnabled(BOOL)=0;
 X(a1) virtual HRESULT STDMETHODCALLTYPE put_IsWebMessageEnabled(BOOL)=0;
 X(a2) virtual HRESULT STDMETHODCALLTYPE put_AreDefaultScriptDialogsEnabled(BOOL)=0;
 X(a3) virtual HRESULT STDMETHODCALLTYPE put_IsStatusBarEnabled(BOOL)=0;
 X(a4) virtual HRESULT STDMETHODCALLTYPE put_AreDevToolsEnabled(BOOL)=0;
 X(a5) virtual HRESULT STDMETHODCALLTYPE put_AreDefaultContextMenusEnabled(BOOL)=0;
};
struct IWVMsgArgs:IUnknown{
 X(a0) virtual HRESULT STDMETHODCALLTYPE get_WebMessageAsJson(LPWSTR*)=0;
};
struct IWVMsgHandler:IUnknown{virtual HRESULT STDMETHODCALLTYPE Invoke(IUnknown*,IWVMsgArgs*)=0;};
struct IWVNavArgs:IUnknown{ // starting to navigate
 virtual HRESULT STDMETHODCALLTYPE get_Uri(LPWSTR*)=0;
 X(a1)X(a2)X(a3)X(a4)virtual HRESULT STDMETHODCALLTYPE put_Cancel(BOOL)=0;
};
struct IWVNewArgs:IUnknown{ // a link that wants a window of its own
 virtual HRESULT STDMETHODCALLTYPE get_Uri(LPWSTR*)=0;
 X(a1)X(a2)virtual HRESULT STDMETHODCALLTYPE put_Handled(BOOL)=0;
};
struct IWVNavHandler:IUnknown{virtual HRESULT STDMETHODCALLTYPE Invoke(IUnknown*,IWVNavArgs*)=0;};
struct IWVNewHandler:IUnknown{virtual HRESULT STDMETHODCALLTYPE Invoke(IUnknown*,IWVNewArgs*)=0;};
struct IWVCdpHandler:IUnknown{virtual HRESULT STDMETHODCALLTYPE Invoke(HRESULT,LPCWSTR)=0;}; // the answer of CallDevToolsProtocolMethod
struct IWVFailHandler:IUnknown{virtual HRESULT STDMETHODCALLTYPE Invoke(IUnknown*,IUnknown*)=0;};
struct IWV:IUnknown{
 virtual HRESULT STDMETHODCALLTYPE get_Settings(IWVSettings**)=0;
 X(Source) X(Navigate)
 virtual HRESULT STDMETHODCALLTYPE NavigateToString(LPCWSTR)=0;
 virtual HRESULT STDMETHODCALLTYPE add_NavigationStarting(IUnknown*,INT64*)=0;X(b1)X(b2)X(b3)X(b4)X(b5)X(b6)X(b7)X(b8)X(b9)virtual HRESULT STDMETHODCALLTYPE add_FrameNavigationStarting(IUnknown*,INT64*)=0;X(b11)X(b12)X(b13)X(b14)X(b15)X(b16)X(b17)virtual HRESULT STDMETHODCALLTYPE add_ProcessFailed(IUnknown*,INT64*)=0;X(b19)
 X(AddScript)X(RemoveScript)X(ExecuteScript)X(CapturePreview)X(Reload)
 virtual HRESULT STDMETHODCALLTYPE PostWebMessageAsJson(LPCWSTR)=0;
 X(PostStr)
 virtual HRESULT STDMETHODCALLTYPE add_WebMessageReceived(IWVMsgHandler*,INT64*)=0;
 X(e0)virtual HRESULT STDMETHODCALLTYPE CallDevToolsProtocolMethod(LPCWSTR,LPCWSTR,IUnknown*)=0;X(e2)X(e3)X(e4)X(e5)X(e6)X(e7)X(e8)virtual HRESULT STDMETHODCALLTYPE add_NewWindowRequested(IUnknown*,INT64*)=0;
};
struct IWVController:IUnknown{
 X(c0) virtual HRESULT STDMETHODCALLTYPE put_IsVisible(BOOL)=0;
 X(c1) virtual HRESULT STDMETHODCALLTYPE put_Bounds(RECT)=0;
 X(c2)X(c3)X(c4)X(c5)X(c6)
 virtual HRESULT STDMETHODCALLTYPE MoveFocus(int)=0;
 X(d0)X(d1)X(d2)X(d3)X(d4)X(d5)X(d6)X(d7)X(d8)X(d9)
 virtual HRESULT STDMETHODCALLTYPE NotifyParentWindowPositionChanged()=0;
 virtual HRESULT STDMETHODCALLTYPE Close()=0;
 virtual HRESULT STDMETHODCALLTYPE get_CoreWebView2(IWV**)=0;
};
struct IWVController2:IUnknown{ X(a0) virtual HRESULT STDMETHODCALLTYPE put_DefaultBackgroundColor(WV_COLOR)=0; };
struct IWVCtlHandler:IUnknown{virtual HRESULT STDMETHODCALLTYPE Invoke(HRESULT,IWVController*)=0;};
struct IWVEnv:IUnknown{virtual HRESULT STDMETHODCALLTYPE CreateController(HWND,IWVCtlHandler*)=0;};
struct IWVEnvHandler:IUnknown{virtual HRESULT STDMETHODCALLTYPE Invoke(HRESULT,IWVEnv*)=0;};
#undef X
static const GUID IID_Ctl2={0xc979903e,0xd4ca,0x4228,{0x92,0xeb,0x47,0xee,0x3f,0xa9,0x6e,0xab}};
static const GUID IID_EnvH={0x4e8a3389,0xc9d8,0x4bd2,{0xb6,0xb5,0x12,0x4f,0xee,0x6c,0xc1,0x4d}};
static const GUID IID_CtlH={0x6c4819f3,0xc9b7,0x4260,{0x81,0x27,0xc9,0xf5,0xbd,0xe7,0xf6,0x8c}};
static const GUID IID_CdpH={0x5c4889f0,0x5ef6,0x4c5a,{0x95,0x2c,0xd8,0xf1,0xb9,0x2d,0x05,0x74}};
static const GUID IID_FailH={0x79e0aea4,0x990b,0x42d9,{0xaa,0x1d,0x0f,0xcc,0x2e,0x5b,0xc7,0xf1}};
static const GUID IID_NavH={0x9adbe429,0xf36d,0x432b,{0x9d,0xdc,0xf8,0x88,0x1f,0xbd,0x76,0xe3}};
static const GUID IID_NewH={0xd4c185fe,0xc81c,0x4989,{0x97,0xaf,0x2d,0x3f,0xa7,0xab,0x56,0x51}};
static const GUID IID_MsgH={0x57213f19,0x00e6,0x49fa,{0x8e,0x07,0x89,0x8e,0xa0,0x1e,0xcb,0xd2}};
template<class I,const GUID*G,class A,class B> struct Handler:I{
 LONG n=1; void(*fn)(A,B); Handler(void(*f)(A,B)):fn(f){}
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID r,void**p)override{ if(r==__uuidof(IUnknown)||r==*G){*p=this;AddRef();return S_OK;} *p=0;return E_NOINTERFACE;}
 ULONG STDMETHODCALLTYPE AddRef()override{return InterlockedIncrement(&n);}
 ULONG STDMETHODCALLTYPE Release()override{LONG k=InterlockedDecrement(&n);if(!k)delete this;return k;}
 HRESULT STDMETHODCALLTYPE Invoke(A a,B b)override{fn(a,b);return S_OK;}
};
