#ifndef __CRTALLOC_H
#define __CRTALLOC_H

#include <membase.h>

class cCrtAlloc : public cMallocBase
{
public:
    STDMETHOD_(void *, Alloc)   (ULONG cb);
    STDMETHOD_(void *, Realloc) (void * pv, ULONG cb);
    STDMETHOD_(void,   Free)    (void * pv);
    STDMETHOD_(ULONG,  GetSize) (void * pv);
    STDMETHOD_(void,   HeapMinimize)();

private:
    ulong m_reserved;
};

#endif /* !__CRTALLOC_H */
