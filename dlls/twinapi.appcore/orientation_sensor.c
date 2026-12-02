/* WinRT sensor factories for hosts without the corresponding sensors. */
#include "private.h"
static const IID accelerometer_statics_iid={0xa5e28b74,0x5a87,0x4a2d,{0xbe,0xcc,0x0f,0x90,0x6e,0xa0,0x61,0xdd}};
static const IID sensor_statics_iid = {0x72ed066f,0x70aa,0x40c6,{0x9b,0x1b,0x34,0x33,0xf7,0x45,0x9b,0x4e}};
static const IID orientation_sensor_statics_iid = {0x10ef8712,0xfb4c,0x428a,{0x89,0x8b,0x27,0x65,0xe4,0x09,0xe6,0x69}};
static const IID gyrometer_statics_iid = {0x83b6e7c9,0xe49d,0x4b39,{0x86,0xe6,0xcd,0x55,0x4b,0xe4,0xc5,0xc1}};
struct sensor_statics;
struct sensor_vtbl { IInspectableVtbl inspectable; HRESULT (WINAPI *get_default)(struct sensor_statics *, IInspectable **); };
struct sensor_statics { const struct sensor_vtbl *lpVtbl; };
struct sensor_factory { IActivationFactory activation; struct sensor_statics statics; const IID *statics_iid; };
static struct sensor_factory factory, accelerometer_factory;
static HRESULT WINAPI query(IActivationFactory *iface, REFIID iid, void **out)
{
    struct sensor_factory *f = CONTAINING_RECORD(iface, struct sensor_factory, activation);

    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid,&IID_IUnknown) || IsEqualGUID(iid,&IID_IInspectable) || IsEqualGUID(iid,&IID_IActivationFactory) || IsEqualGUID(iid,&IID_IAgileObject)) *out=&f->activation;
    else if (IsEqualGUID(iid,f->statics_iid)) *out=&f->statics;
    else return E_NOINTERFACE;
    return S_OK;
}
static ULONG WINAPI ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI iids(IActivationFactory *iface, ULONG *count, IID **out) { return E_NOTIMPL; }
static HRESULT WINAPI name(IActivationFactory *iface, HSTRING *out) { return E_NOTIMPL; }
static HRESULT WINAPI trust(IActivationFactory *iface, TrustLevel *out) { if (!out) return E_POINTER; *out=BaseTrust; return S_OK; }
static HRESULT WINAPI activate(IActivationFactory *iface, IInspectable **out) { return E_NOTIMPL; }
static const IActivationFactoryVtbl factory_vtbl={query,ref,ref,iids,name,trust,activate};
static HRESULT WINAPI statics_query(IInspectable *iface,REFIID iid,void **out) { struct sensor_factory *f=CONTAINING_RECORD(iface,struct sensor_factory,statics); return query(&f->activation,iid,out); }
static ULONG WINAPI statics_ref(IInspectable *iface) { return 2; }
static HRESULT WINAPI statics_iids(IInspectable *iface,ULONG *count,IID **out) { return E_NOTIMPL; }
static HRESULT WINAPI statics_name(IInspectable *iface,HSTRING *out) { return E_NOTIMPL; }
static HRESULT WINAPI statics_trust(IInspectable *iface,TrustLevel *out) { return trust(&factory.activation,out); }
static HRESULT WINAPI get_default(struct sensor_statics *iface,IInspectable **out) { if (!out) return E_POINTER; *out=NULL; return S_OK; }
static const struct sensor_vtbl statics_vtbl={{statics_query,statics_ref,statics_ref,statics_iids,statics_name,statics_trust},get_default};
static struct sensor_factory factory={{&factory_vtbl},{&statics_vtbl},&sensor_statics_iid};
static struct sensor_factory accelerometer_factory={{&factory_vtbl},{&statics_vtbl},&accelerometer_statics_iid};
IActivationFactory *orientation_sensor_factory=&factory.activation;
IActivationFactory *acceleration_sensor_factory=&accelerometer_factory.activation;

static struct sensor_factory full_orientation_factory = {{&factory_vtbl}, {&statics_vtbl}, &orientation_sensor_statics_iid};
static struct sensor_factory gyrometer_factory = {{&factory_vtbl}, {&statics_vtbl}, &gyrometer_statics_iid};
IActivationFactory *full_orientation_sensor_factory = &full_orientation_factory.activation;
IActivationFactory *gyrometer_sensor_factory = &gyrometer_factory.activation;
