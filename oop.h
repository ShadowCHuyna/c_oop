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

#ifndef OOP_PUBDEF
    #define OOP_PUBDEF extern
#endif

// ================= VTABLE =================
// A class vtable is a plain array that maps an interface id to the
// heap-allocated interface implementation (void*). The id is the byte-offset
// of the interface's weak sentinel within the single linker-built `oop_ifaces`
// section (see OOP_IFACE_SENTINEL / OOP_IFACE_ID below). Because the weak
// symbols merge at link time, the offset is identical in every translation
// unit no matter in which order headers are included, so dispatch is one array
// load + one indirect call — no hashing, no per-TU counters.
//
// Requires a GNU-compatible linker (GNU ld/gold/lld, i.e. gcc/clang) that
// defines the __start_/__stop_ symbols around orphan sections.

extern unsigned char __start_oop_ifaces[];
extern unsigned char __stop_oop_ifaces[];

typedef struct __VTable {
    void** slots;    // interface-id -> interface-impl
    size_t nslots;   // capacity == size of the merged `oop_ifaces` section
    bool   isInit;   // has __VTableInitializer_##ClassName() been called?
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
    if (vtable->slots == NULL || key >= vtable->nslots) return NULL;
    return vtable->slots[key] ? &vtable->slots[key] : NULL;
}

OOP_PUBDEF void** __OOP_vtable_put(__VTable* vtable, uintptr_t key);

// ================= CONSTRUCTIONS =================

typedef struct Object Object;

#define CLASS(ClassName)                                                \
    extern __VTable __VTable_##ClassName;                               \
    extern void __VTableInitializer_##ClassName(__VTable* __vtablesHt); \
    typedef struct ClassName

// Every interface gets a tiny weak sentinel byte placed into the `oop_ifaces`
// section. The linker gathers the bytes of every TU into one section and binds
// every weak symbol to a single copy, so the sentinel's offset within that
// section (see OOP_IFACE_ID) is the same in every TU — no matter in which
// order the headers were included (unlike a per-TU __COUNTER__ based id).
#if defined(__GNUC__) || defined(__clang__)
    #define OOP_IFACE_SENTINEL(Name) \
        __attribute__((weak, section("oop_ifaces"))) unsigned char __INTERFACE_##Name = 0;
#elif defined(_MSC_VER)
    #error "oop.h linear vtable requires a GNU-compatible linker (gcc/clang); MSVC is not supported"
#else
    #error "oop.h requires GCC/Clang + GNU ld for the linear vtable"
#endif

#define INTERFACE(InterfaceName)      \
    OOP_IFACE_SENTINEL(InterfaceName) \
    typedef struct InterfaceName

#define OOP_IFACE_ID(InterfaceName) \
    ((uintptr_t)(&__INTERFACE_##InterfaceName - __start_oop_ifaces))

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
    if (vtable->slots == NULL) {
        vtable->nslots = (size_t)(__stop_oop_ifaces - __start_oop_ifaces);
        if (vtable->nslots == 0) vtable->nslots = 1; // defensive
        vtable->slots = OOP_CALLOC(vtable->nslots, sizeof(void*));
        if (vtable->slots == NULL) {
            sprintf(OOP_strerror, "%s:%d __OOP_vtable_put calloc err: %s\n",
                    __FILE__, __LINE__, strerror(errno));
            OOP_errno = OOP_VTABLE_PUT_ERR;
            return NULL;
        }
    }
    if (key >= vtable->nslots) { // cannot happen: key is an offset inside the section
        sprintf(OOP_strerror, "%s:%d __OOP_vtable_put key out of range\n", __FILE__, __LINE__);
        OOP_errno = OOP_VTABLE_PUT_ERR;
        return NULL;
    }
    return &vtable->slots[key];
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