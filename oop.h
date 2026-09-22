#ifndef _OOP_H
#define _OOP_H

#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#ifndef OOP_MALLOC
    #define OOP_MALLOC(sz)       malloc(sz)
    #define OOP_CALLOC(n, sz)    calloc(n, sz)
    #define OOP_REALLOC(ptr, sz) realloc(ptr, sz)
#endif

// The class vtables are implemented on top of the public-domain hash table
// ht.h (https://github.com/tsoding/ht.h). Its helpers are `static` and used
// through macros, so (as ht.h's docs recommend) the implementation is embedded
// into every translation unit that includes oop.h. Hash-table storage goes
// through OOP_MALLOC like the rest of the library.
#ifndef HT_MALLOC
    #define HT_MALLOC OOP_MALLOC
    #define HT_FREE   free
#endif
#define HT_PUBDEF static
#define HT_IMPLEMENTATION
// ht.h defines many helpers we don't use, silence -Wunused-function.
#if defined(_MSC_VER)
    #pragma warning(push)
    #pragma warning(disable: 4505) // unreferenced local function has been removed
#endif
#if defined(__GNUC__) || defined(__clang__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "ht.h"
#if defined(__GNUC__) || defined(__clang__)
    #pragma GCC diagnostic pop
#endif
#if defined(_MSC_VER)
    #pragma warning(pop)
#endif

#ifndef OOP_PUBDEF
    #define OOP_PUBDEF extern
#endif

// ================= VTABLE =================
// A vtable is a hash table mapping an interface id to the heap-allocated
// interface implementation (void*). The id is the address of the interface's
// sentinel (see OOP_IFACE_SENTINEL below): it's the same in every translation
// unit because weak/selectany symbols merge at link time.

typedef Ht(uintptr_t, void*) __VTableHt;

typedef struct __VTable {
    __VTableHt ht;       // interface-id -> interface-impl
    bool        isInit;  // has __VTableInitializer_##ClassName() been called?
} __VTable;

enum OOP_ERRS {
    OOP_FINE,
    OOP_VTABLE_IMPLEMENT_ERR,
    OOP_VTABLE_INIT_ERR,
    OOP_VTABLE_PUT_ERR,
    OOP_METHOD_ERR
};

extern enum OOP_ERRS OOP_errno;
extern char OOP_strerror[256];

static inline void** __OOP_vtable_find(__VTable* vtable, uintptr_t key) {
    return ht_find(&vtable->ht, key);
}

OOP_PUBDEF void** __OOP_vtable_put(__VTable* vtable, uintptr_t key);

// ================= CONSTRUCTIONS =================

typedef struct Object Object;

#define CLASS(ClassName)                                                \
    extern __VTable __VTable_##ClassName;                               \
    extern void __VTableInitializer_##ClassName(__VTable* __vtablesHt); \
    typedef struct ClassName

// Every interface gets a tiny sentinel variable, the address of which serves
// as its unique id. Declared weak (GCC/Clang) or selectany (MSVC) in every
// translation unit, the linker merges them into a single symbol, so
// &__INTERFACE_##Name is the same value in all TUs no matter in which order
// headers are included (unlike a per-TU __COUNTER__ based id).
#if defined(__GNUC__) || defined(__clang__)
    #define OOP_IFACE_SENTINEL(Name) \
        __attribute__((weak)) unsigned char __INTERFACE_##Name;
#elif defined(_MSC_VER)
    #define OOP_IFACE_SENTINEL(Name) \
        __declspec(selectany) unsigned char __INTERFACE_##Name = 0;
#else
    #error "oop.h requires weak (GCC/Clang) or selectany (MSVC) symbols for interface ids"
#endif

#define INTERFACE(InterfaceName)      \
    OOP_IFACE_SENTINEL(InterfaceName) \
    typedef struct InterfaceName

#define OOP_IFACE_ID(InterfaceName) ((uintptr_t)&__INTERFACE_##InterfaceName)

#define CONSTRUCTOR(ClassName) void __Constructor_##ClassName

#define VTABLE(ClassName)                \
    __VTable __VTable_##ClassName = {0}; \
    void __VTableInitializer_##ClassName(__VTable* __vtablesHt)

// ================= INTERFACE =================

#define CONSTRUCT(ClassName, self, ...) do {          \
    Object *__super = (Object *)(self);               \
    __super->vTable = &__VTable_##ClassName;          \
    __super->size = sizeof(ClassName);                \
    __Constructor_##ClassName((self), ##__VA_ARGS__); \
    __VTable_##ClassName.isInit = true;               \
} while(0)

#define SETUP_VTABLE(ClassName, self) do {                          \
    if (!__VTable_##ClassName.isInit) {                             \
        __VTableInitializer_##ClassName(&__VTable_##ClassName);     \
        __VTable_##ClassName.isInit = true;                         \
    }                                                               \
    if(!((Object*)(self))->vTable->isInit)                          \
        __VTableInitializer_##ClassName(((Object*)(self))->vTable); \
} while(0)

#define SUPER(ClassName, ParentClassName, self, ...) do {                     \
    __Constructor_##ParentClassName((ParentClassName*)(self), ##__VA_ARGS__); \
    if(!((Object*)(self))->vTable->isInit)                                    \
        SETUP_VTABLE(ClassName, self);                                        \
} while(0)

#define IMPLEMENT(InterfaceName) __extension__({                                     \
    void** __vtable = __OOP_vtable_find(__vtablesHt, OOP_IFACE_ID(InterfaceName));   \
    if (__vtable == NULL) {                                                          \
        __vtable = __OOP_vtable_put(__vtablesHt, OOP_IFACE_ID(InterfaceName));       \
        if(__vtable == NULL) {                                                       \
            sprintf(OOP_strerror, "%s:%d IMPLEMENT(%s) vtable put err: %s\n",        \
                         __FILE__, __LINE__, #InterfaceName, strerror(errno));       \
            OOP_errno = OOP_VTABLE_IMPLEMENT_ERR;                                    \
        } else {                                                                     \
            *__vtable = OOP_MALLOC(sizeof(InterfaceName));                           \
            if (*__vtable == NULL) {                                                 \
                sprintf(OOP_strerror, "%s:%d IMPLEMENT(%s) malloc vtable err: %s\n", \
                            __FILE__, __LINE__, #InterfaceName, strerror(errno));    \
                OOP_errno = OOP_VTABLE_IMPLEMENT_ERR;                                \
            }                                                                        \
        }                                                                            \
    }                                                                                \
    (InterfaceName*)*__vtable;                                                       \
})

#define METHOD(Obj, InterfaceName) __extension__({                                                              \
    void** __vtable = __OOP_vtable_find(((Object*)(Obj))->vTable, OOP_IFACE_ID(InterfaceName));                 \
    if (__vtable == NULL) {                                                                                     \
        sprintf(OOP_strerror, "%s:%d FATAL: METHOD(%s) not implemented\n", __FILE__, __LINE__, #InterfaceName); \
        OOP_errno = OOP_METHOD_ERR;                                                                             \
    }                                                                                                           \
    ((InterfaceName*)*__vtable);                                                                                \
})

#define SUPER_METHOD(ClassName, InterfaceName) __extension__({                                                                        \
    void** __vtable = __OOP_vtable_find(&__VTable_##ClassName, OOP_IFACE_ID(InterfaceName));                                          \
    if (__vtable == NULL) {                                                                                                           \
        sprintf(OOP_strerror, "%s:%d FATAL: SUPER_METHOD(%s, %s) not implemented\n", __FILE__, __LINE__, #ClassName, #InterfaceName); \
        OOP_errno = OOP_METHOD_ERR;                                                                                                   \
    }                                                                                                                                 \
    ((InterfaceName*)*__vtable);                                                                                                      \
})

#define GET_VTABLE(Obj, InterfaceName) __OOP_vtable_find(((Object*)(Obj))->vTable, OOP_IFACE_ID(InterfaceName))

#define GET_SUPER_VTABLE(ClassName, InterfaceName) __OOP_vtable_find(&__VTable_##ClassName, OOP_IFACE_ID(InterfaceName))

// ================= BASE =================

#define ObjectFields __VTable *vTable; size_t size;
CLASS(Object) { ObjectFields } Object;

INTERFACE(IObject) {
    void (*Destructor)(Object*);
    int  (*Equals)(Object*, Object*);
    int  (*ToString)(Object*, char* buf, size_t len);
} IObject;

CONSTRUCTOR(Object)(Object *obj);

#ifdef OOP_IMPLEMENTATION

enum OOP_ERRS OOP_errno = OOP_FINE;
char OOP_strerror[256] = {0};

OOP_PUBDEF void** __OOP_vtable_put(__VTable* vtable, uintptr_t key) {
    void** slot = ht_put(&vtable->ht, key);
    if (slot == NULL) { // ht_put is not expected to fail, but stay safe anyway
        sprintf(OOP_strerror, "%s:%d __OOP_vtable_put err: %s\n",
                __FILE__, __LINE__, strerror(errno));
        OOP_errno = OOP_VTABLE_PUT_ERR;
    }
    return slot;
}

static int ObjectEquals(Object* self, Object* obj) {
    if (self->vTable != obj->vTable) return -1;
    return memcmp(self, obj, self->size);
}

static int ObjectToString(Object* self, char* buf, size_t len) {
    return snprintf(buf, len, "Object at %p (size=%zu) vtable: %p", (void*)self, self->size, self->vTable);
}

static void ObjectDestructor(Object *obj) { (void)obj; }

CONSTRUCTOR(Object)(Object *self) { 
    if(!self->vTable->isInit)
        SETUP_VTABLE(Object, self);
}

VTABLE(Object) {
    *IMPLEMENT(IObject) = (IObject){
        .Destructor = ObjectDestructor,
        .Equals     = ObjectEquals,
        .ToString   = ObjectToString,
    };
}

#endif
#endif