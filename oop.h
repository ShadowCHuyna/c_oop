#ifndef OOP_H
#define OOP_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>

#ifndef OOP_MALLOC
    #define OOP_MALLOC(sz)       malloc(sz)
    #define OOP_CALLOC(n, sz)    calloc(n, sz)
    #define OOP_REALLOC(ptr, sz) realloc(ptr, sz)
    #define OOP_FREE(ptr)        free(ptr)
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

// ================= INTERFACE IDS =================
// An interface gets a numeric id at run time. The first unit that uses an
// interface (via IMPLEMENT / METHOD / GET_VTABLE) asks the one-per-program
// name registry (oop_iface_register) for its id and caches it in a per-TU
// static. Ids are dense (0, 1, 2, ...) in registration order, so an id never
// needs a probe or a collision check: the vtable is a plain dynamic array
// indexed by id.
//
// The registry lives in the single translation unit compiled with
// OOP_IMPLEMENTATION. A natural layout is to build that unit as its own
// shared library (liboop.so, the "usual dll" pattern) and link every class
// library against it. Every unit asks the same registry, so the same
// interface name yields the same id across translation units and across
// executable / shared-object boundaries — no linker magic, no weak symbols,
// no sections.
//
// NB: the registry and the per-TU caches are NOT synchronized. Register
// interfaces / construct objects before sharing them between threads.

// Runtime registry lookup/registration. Definition lives in the single
// OOP_IMPLEMENTATION unit (e.g. a stand-alone runtime .so built from oop.h).
OOP_PUBDEF uintptr_t oop_iface_register(const char* name);

// ================= VTABLE =================
// A class vtable maps an interface id to the heap-allocated interface
// implementation. Ids are dense run-time values, so the vtable is a plain
// dynamic array indexed by id: dispatch is one bounds check + one array load +
// one indirect call — no hashing, no probing. Dispatch runs at ~2-3 ns/call on
// gcc/clang -O2.
//
// The array is allocated lazily on the first IMPLEMENT and grows to the
// highest id the class implements + 1; slots for interfaces the class does
// not implement stay NULL ("holes").
//
// NB: lazy init is not synchronized; construct objects before sharing them
// between threads.

typedef struct OOP_VTable {
    void** slots;    // interface-id -> interface-impl (dynamic array)
    size_t nslots;   // capacity; grows to the highest implemented id + 1
    bool   isInit;   // has OOP_VTableInitializer_##ClassName() been called?
} OOP_VTable;

// Non-fatal lookup: returns a pointer to the vtable slot, or NULL when the
// interface id is out of range or the slot is empty (a hole).
static inline void** OOP_vtable_find(OOP_VTable* vt, uintptr_t key) {
    if (vt->slots == NULL || key >= vt->nslots) return NULL;
    return vt->slots[key] ? &vt->slots[key] : NULL;
}

// Non-fatal lookup of the implementation itself (void*), or NULL.
static inline void* OOP_vtable_get(OOP_VTable* vt, uintptr_t key) {
    void** slot = OOP_vtable_find(vt, key);
    return slot ? *slot : NULL;
}

// Allocation path for IMPLEMENT; aborts on failure (fail-fast).
OOP_PUBDEF void** OOP_vtable_put(OOP_VTable* vt, uintptr_t key);

// ================= CONSTRUCTIONS =================

typedef struct Object Object;

#define CLASS(ClassName)                                               \
    extern OOP_VTable OOP_VTable_##ClassName;                          \
    extern void OOP_VTableInitializer_##ClassName(OOP_VTable* oop_vt); \
    typedef struct ClassName

// INTERFACE declares the interface struct AND this unit's id cache for it.
// The id is registered lazily on first use (IMPLEMENT / METHOD/GET_VTABLE).

#if defined(__GNUC__) || defined(__clang__)
    #define INTERFACE(InterfaceName)                                          \
        static uintptr_t oop_iface_id_##InterfaceName                          \
            __attribute__((unused)) = (uintptr_t)-1;                           \
        typedef struct InterfaceName
#else
    #error "oop.h: INTERFACE requires GCC or Clang"
#endif

#define OOP_IFACE_ID(InterfaceName) \
    (oop_iface_id_##InterfaceName != (uintptr_t)-1 \
        ? oop_iface_id_##InterfaceName \
        : (oop_iface_id_##InterfaceName = oop_iface_register(#InterfaceName)))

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
//      interfaces (e.g. IObject) onto the derived vtable. This second step is a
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

// ---- interface registry: one per program ----
// Lives in this single OOP_IMPLEMENTATION unit. If it is built as its own
// shared library (the "usual dll" pattern), every class library and every
// executable in the program links against it and shares this registry.
// Names are string literals (#InterfaceName), never freed.

typedef struct OOP_IFaceReg {
    const char* name;  // string literal, static storage, never freed
    uintptr_t   id;
} OOP_IFaceReg;

static OOP_IFaceReg* oop_iface_reg;
static size_t oop_iface_reg_n;
static size_t oop_iface_reg_cap;

OOP_PUBDEF uintptr_t oop_iface_register(const char* name) {
    for (size_t i = 0; i < oop_iface_reg_n; i++)
        if (strcmp(oop_iface_reg[i].name, name) == 0)
            return oop_iface_reg[i].id;
    if (oop_iface_reg_n == oop_iface_reg_cap) {
        oop_iface_reg_cap = oop_iface_reg_cap ? oop_iface_reg_cap * 2 : 16;
        OOP_IFaceReg* nr = OOP_REALLOC(oop_iface_reg,
                                       oop_iface_reg_cap * sizeof(OOP_IFaceReg));
        if (nr == NULL)
            OOP_FATAL("oop_iface_register: out of memory (%zu entries)",
                      oop_iface_reg_cap);
        oop_iface_reg = nr;
    }
    OOP_IFaceReg* e = &oop_iface_reg[oop_iface_reg_n];
    e->name = name;
    e->id   = oop_iface_reg_n;
    return oop_iface_reg_n++;
}

// Vtable array path for IMPLEMENT: lazy alloc + grow to key + 1. Fail-fast on
// allocation failure.
OOP_PUBDEF void** OOP_vtable_put(OOP_VTable* vt, uintptr_t key) {
    if (vt->slots == NULL) { // first registration: small initial capacity
        vt->slots = OOP_CALLOC(8, sizeof(void*));
        if (vt->slots == NULL)
            OOP_FATAL("OOP_vtable_put: out of memory (%zu slots)", (size_t)8);
        vt->nslots = 8;
    }
    if (key >= vt->nslots) { // grow: make room up to key + 1
        size_t ncap = vt->nslots * 2;
        if (ncap <= key + 1) ncap = key + 1;
        void** ns = OOP_REALLOC(vt->slots, ncap * sizeof(void*));
        if (ns == NULL)
            OOP_FATAL("OOP_vtable_put: out of memory (%zu slots)", ncap);
        memset(ns + vt->nslots, 0, (ncap - vt->nslots) * sizeof(void*));
        vt->slots = ns;
        vt->nslots = ncap;
    }
    return &vt->slots[key];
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