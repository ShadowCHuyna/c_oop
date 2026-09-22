#ifndef OOP_H
#define OOP_H

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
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

// ================= ERRORS =================
// Error handling is fail-fast on purpose. A missing interface implementation
// or an allocation failure is a programming error, not a recoverable runtime
// condition, so METHOD / SUPER_METHOD / IMPLEMENT print a diagnostic to
// stderr and abort() the process. There is no error channel to check (no
// OOP_errno / OOP_strerror). If you need a non-fatal lookup, use
// GET_VTABLE / GET_SUPER_VTABLE — they return NULL instead of aborting.

#if defined(__GNUC__) || defined(__clang__)
    static inline void OOP_fatal(const char* fmt, ...)
        __attribute__((noreturn, format(printf, 1, 2)));
#else
    static inline void OOP_fatal(const char* fmt, ...);
#endif

static inline void OOP_fatal(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    abort();
}

#define OOP_FATAL(fmt, ...) \
    OOP_fatal("%s:%d: " fmt, __FILE__, __LINE__, ##__VA_ARGS__)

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
// defines the __start_/__stop_ symbols around orphan sections. Those two
// symbols keep the __ prefix on purpose: the linker synthesizes them with
// exactly these names (part of the GNU ld ABI).

extern unsigned char __start_oop_ifaces[];  // linker-provided
extern unsigned char __stop_oop_ifaces[];   // linker-provided

typedef struct OOP_VTable {
    void** slots;    // interface-id -> interface-impl
    size_t nslots;   // capacity == size of the merged `oop_ifaces` section
    bool   isInit;   // has OOP_VTableInitializer_##ClassName() been called?
} OOP_VTable;

// Non-fatal lookup: returns a pointer to the vtable slot, or NULL when the
// interface id is absent / the implementation has not been registered yet.
static inline void** OOP_vtable_find(OOP_VTable* vtable, uintptr_t key) {
    if (vtable->slots == NULL || key >= vtable->nslots) return NULL;
    return vtable->slots[key] ? &vtable->slots[key] : NULL;
}

// Non-fatal lookup of the implementation itself (void*), or NULL.
static inline void* OOP_vtable_get(OOP_VTable* vtable, uintptr_t key) {
    void** slot = OOP_vtable_find(vtable, key);
    return slot ? *slot : NULL;
}

// Allocation path for IMPLEMENT; aborts on failure (fail-fast).
OOP_PUBDEF void** OOP_vtable_put(OOP_VTable* vtable, uintptr_t key);

// ================= CONSTRUCTIONS =================

typedef struct Object Object;

#define CLASS(ClassName)                                               \
    extern OOP_VTable OOP_VTable_##ClassName;                          \
    extern void OOP_VTableInitializer_##ClassName(OOP_VTable* oop_vt); \
    typedef struct ClassName

// Every interface gets a tiny weak sentinel byte placed into the `oop_ifaces`
// section. The linker gathers the bytes of every TU into one section and binds
// every weak symbol to a single copy, so the sentinel's offset within that
// section (see OOP_IFACE_ID) is the same in every TU — no matter in which
// order the headers were included (unlike a per-TU __COUNTER__ based id).
#if defined(__GNUC__) || defined(__clang__)
    #define OOP_IFACE_SENTINEL(Name) \
        __attribute__((weak, section("oop_ifaces"))) unsigned char oop_iface_##Name = 0;
#elif defined(_MSC_VER)
    #error "oop.h linear vtable requires a GNU-compatible linker (gcc/clang); MSVC is not supported"
#else
    #error "oop.h requires GCC/Clang + GNU ld for the linear vtable"
#endif

#define INTERFACE(InterfaceName)      \
    OOP_IFACE_SENTINEL(InterfaceName) \
    typedef struct InterfaceName

#define OOP_IFACE_ID(InterfaceName) \
    ((uintptr_t)(&oop_iface_##InterfaceName - __start_oop_ifaces))

#define CONSTRUCTOR(ClassName) void OOP_Constructor_##ClassName

#define VTABLE(ClassName)                    \
    OOP_VTable OOP_VTable_##ClassName = {0}; \
    void OOP_VTableInitializer_##ClassName(OOP_VTable* oop_vt)

// ================= INTERFACE =================

#define CONSTRUCT(ClassName, self, ...) do {            \
    Object *oop_super = (Object *)(self);               \
    oop_super->vTable = &OOP_VTable_##ClassName;        \
    oop_super->size = sizeof(ClassName);                \
    OOP_Constructor_##ClassName((self), ##__VA_ARGS__); \
    OOP_VTable_##ClassName.isInit = true;               \
} while(0)

// SETUP_VTABLE runs ClassName's initializer on two vtables:
//   1. the class's own global vtable OOP_VTable_##ClassName;
//   2. the object's vtable (self->vTable). For a derived object that is the
//      most-derived vtable, which is how a base class registers its own
//      interfaces (e.g. IObject) on the derived vtable. This second step is a
//      no-op when self->vTable is already initialized.
// NB: lazy init is not synchronized; construct objects before sharing them
// between threads.
#define SETUP_VTABLE(ClassName, self) do {                          \
    if (!OOP_VTable_##ClassName.isInit) {                           \
        OOP_VTableInitializer_##ClassName(&OOP_VTable_##ClassName); \
        OOP_VTable_##ClassName.isInit = true;                       \
    }                                                               \
    if (!((Object*)(self))->vTable->isInit)                         \
        OOP_VTableInitializer_##ClassName(((Object*)(self))->vTable); \
} while(0)

#define SUPER(ClassName, ParentClassName, self, ...) do {                     \
    OOP_Constructor_##ParentClassName((ParentClassName*)(self), ##__VA_ARGS__); \
    if (!((Object*)(self))->vTable->isInit)                                   \
        SETUP_VTABLE(ClassName, self);                                        \
} while(0)

// IMPLEMENT yields a writable pointer to the per-class interface struct in the
// vtable, allocating it once on first use. Aborts on allocation failure.
#define IMPLEMENT(InterfaceName) __extension__({                          \
    void** oop_slot = OOP_vtable_find(oop_vt, OOP_IFACE_ID(InterfaceName)); \
    if (oop_slot == NULL) {                                               \
        oop_slot = OOP_vtable_put(oop_vt, OOP_IFACE_ID(InterfaceName));   \
        *oop_slot = OOP_MALLOC(sizeof(InterfaceName));                    \
        if (*oop_slot == NULL)                                            \
            OOP_FATAL("IMPLEMENT(%s): out of memory", #InterfaceName);    \
    }                                                                     \
    (InterfaceName*)*oop_slot;                                            \
})

// METHOD dispatches: aborts (fail-fast) if the interface is not implemented.
#define METHOD(Obj, InterfaceName) __extension__({                                   \
    void* oop_impl = OOP_vtable_get(((Object*)(Obj))->vTable, OOP_IFACE_ID(InterfaceName)); \
    if (oop_impl == NULL)                                                             \
        OOP_FATAL("METHOD(%s): interface not implemented", #InterfaceName);           \
    (InterfaceName*)oop_impl;                                                         \
})

#define SUPER_METHOD(ClassName, InterfaceName) __extension__({              \
    void* oop_impl = OOP_vtable_get(&OOP_VTable_##ClassName,                \
                                    OOP_IFACE_ID(InterfaceName));           \
    if (oop_impl == NULL)                                                   \
        OOP_FATAL("SUPER_METHOD(%s, %s): interface not implemented",        \
                  #ClassName, #InterfaceName);                              \
    (InterfaceName*)oop_impl;                                               \
})

// Non-fatal variants: return the interface struct pointer or NULL (no abort).
// Use them to check the presence of an implementation before dispatching.
#define GET_VTABLE(Obj, InterfaceName) \
    ((InterfaceName*)OOP_vtable_get(((Object*)(Obj))->vTable, OOP_IFACE_ID(InterfaceName)))

#define GET_SUPER_VTABLE(ClassName, InterfaceName) \
    ((InterfaceName*)OOP_vtable_get(&OOP_VTable_##ClassName, OOP_IFACE_ID(InterfaceName)))

// ================= BASE =================

#define ObjectFields OOP_VTable *vTable; size_t size;
CLASS(Object) { ObjectFields } Object;

INTERFACE(IObject) {
    void (*Destructor)(Object*);
    int  (*Equals)(Object*, Object*);
    int  (*ToString)(Object*, char* buf, size_t len);
} IObject;

CONSTRUCTOR(Object)(Object *obj);

#ifdef OOP_IMPLEMENTATION

OOP_PUBDEF void** OOP_vtable_put(OOP_VTable* vtable, uintptr_t key) {
    if (vtable->slots == NULL) {
        vtable->nslots = (size_t)(__stop_oop_ifaces - __start_oop_ifaces);
        if (vtable->nslots == 0) vtable->nslots = 1; // defensive
        vtable->slots = OOP_CALLOC(vtable->nslots, sizeof(void*));
        if (vtable->slots == NULL)
            OOP_FATAL("OOP_vtable_put: out of memory (%zu slots)", vtable->nslots);
    }
    if (key >= vtable->nslots) // cannot happen: key is an offset inside the section
        OOP_FATAL("OOP_vtable_put: interface id %llu out of range (%zu slots)",
                  (unsigned long long)key, vtable->nslots);
    return &vtable->slots[key];
}

// Default equality is identity: two distinct instances are not equal.
// A raw memcmp over the object would be wrong — structs carry uninitialized
// padding bytes — so classes that need value equality must override Equals.
static int ObjectEquals(Object* self, Object* obj) {
    return self == obj ? 0 : -1;
}

static int ObjectToString(Object* self, char* buf, size_t len) {
    return snprintf(buf, len, "Object at %p (size=%zu) vtable: %p",
                    (void*)self, self->size, (void*)self->vTable);
}

static void ObjectDestructor(Object *obj) { (void)obj; }

CONSTRUCTOR(Object)(Object *self) {
    if (!self->vTable->isInit)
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