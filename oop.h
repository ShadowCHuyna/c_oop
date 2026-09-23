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
    #define OOP_FREE(ptr)        free(ptr)
#endif

#ifndef OOP_PUBDEF
    #define OOP_PUBDEF extern
#endif

// ================= INTERFACE ID MODE =================
// An interface gets a numeric id that addresses its slot in a class vtable.
// Two schemes are available; pick one per program (default: HASH):
//
//   OOP_IFACE_ID_MODE_HASH (1, default)
//       id = FNV-1a 64-bit hash of the interface name, computed at compile
//       time. Deterministic in every translation unit AND across executable /
//       shared-object boundaries: no linker machinery is involved, so a class
//       can live in a .so while the main program dispatches METHOD /
//       GET_VTABLE through it. This is the mode for class libraries.
//
//   OOP_IFACE_ID_MODE_OFFSET (0)
//       id = byte offset of a weak sentinel inside the single linker-built
//       `oop_ifaces` section. Gives a flat O(1) array and whole-program
//       dedup, but the offset is a property of ONE link unit — it is NOT a
//       stable cross-.so ABI (two units can compute different ids for the
//       same interface, or two interfaces can land on the same id).
//
// Select before including this header:
//   #define OOP_IFACE_ID_MODE 0        (offset)   — or 1 (hash, default)
#define OOP_IFACE_ID_MODE_OFFSET 0
#define OOP_IFACE_ID_MODE_HASH   1
#ifndef OOP_IFACE_ID_MODE
    #define OOP_IFACE_ID_MODE OOP_IFACE_ID_MODE_HASH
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
// A class vtable maps an interface id to the heap-allocated interface
// implementation. Dispatch is one lookup + one indirect call
// (hash mode ~3.4 ns/call on gcc -O2, ~3.0 on clang; offset mode ~2.2).
// The lookup differs per id mode:
//
//   HASH:   vtable = open-addressed hash table; the bucket is key & mask and
//           a dispatch probes one bucket plus one id verification. Cost does
//           not depend on the number of interfaces in the program — only on
//           the interfaces the CLASS implements (0-25% load, one probe).
//   OFFSET: vtable = plain array indexed by the offset; allocation of the
//           array is driven by the size of the linked `oop_ifaces` section.
//
// NB: lazy init is not synchronized; construct objects before sharing them
// between threads.

#if OOP_IFACE_ID_MODE == OOP_IFACE_ID_MODE_HASH

// ---- Hash mode ----
// The vtable is an open-addressed hash table keyed by the full interface
// hash: bucket = key & mask (mask = capacity-1, capacity is a power of two
// kept at >= 4 * nslots, i.e. load factor <= 25%). A dispatch is one bucket
// probe plus one id verification; table growth/rehash happens only at
// class-init time, never in the hot path.

// Compile-time FNV-1a 64 over the interface name, unrolled 65 steps. Each
// step expands the previous accumulator exactly once, so the whole chain is a
// constant expression of LINEAR size that gcc/clang fold into an immediate at
// the call site: DISPATCH does no hashing at all, and the id is identical in
// every TU and across .so/exe. Bytes past the NUL are zero and are folded in
// (the string is hashed as if zero-padded to 65 bytes); names longer than 64
// chars collide by prefix — keep interface names at most 64 chars.
#define OOP_HASH_CHAR(s, i) ((size_t)(i) < sizeof(s) - 1 ? (uint64_t)(unsigned char)(s)[i] : 0)
#define OOP_HASH_STEP(h, c) (((h) ^ (c)) * UINT64_C(1099511628211))
#define OOP_HASH_0(s) OOP_HASH_STEP(UINT64_C(14695981039346656037), OOP_HASH_CHAR(s, 0))
#define OOP_HASH_1(s) OOP_HASH_STEP(OOP_HASH_0(s), OOP_HASH_CHAR(s, 1))
#define OOP_HASH_2(s) OOP_HASH_STEP(OOP_HASH_1(s), OOP_HASH_CHAR(s, 2))
#define OOP_HASH_3(s) OOP_HASH_STEP(OOP_HASH_2(s), OOP_HASH_CHAR(s, 3))
#define OOP_HASH_4(s) OOP_HASH_STEP(OOP_HASH_3(s), OOP_HASH_CHAR(s, 4))
#define OOP_HASH_5(s) OOP_HASH_STEP(OOP_HASH_4(s), OOP_HASH_CHAR(s, 5))
#define OOP_HASH_6(s) OOP_HASH_STEP(OOP_HASH_5(s), OOP_HASH_CHAR(s, 6))
#define OOP_HASH_7(s) OOP_HASH_STEP(OOP_HASH_6(s), OOP_HASH_CHAR(s, 7))
#define OOP_HASH_8(s) OOP_HASH_STEP(OOP_HASH_7(s), OOP_HASH_CHAR(s, 8))
#define OOP_HASH_9(s) OOP_HASH_STEP(OOP_HASH_8(s), OOP_HASH_CHAR(s, 9))
#define OOP_HASH_10(s) OOP_HASH_STEP(OOP_HASH_9(s), OOP_HASH_CHAR(s, 10))
#define OOP_HASH_11(s) OOP_HASH_STEP(OOP_HASH_10(s), OOP_HASH_CHAR(s, 11))
#define OOP_HASH_12(s) OOP_HASH_STEP(OOP_HASH_11(s), OOP_HASH_CHAR(s, 12))
#define OOP_HASH_13(s) OOP_HASH_STEP(OOP_HASH_12(s), OOP_HASH_CHAR(s, 13))
#define OOP_HASH_14(s) OOP_HASH_STEP(OOP_HASH_13(s), OOP_HASH_CHAR(s, 14))
#define OOP_HASH_15(s) OOP_HASH_STEP(OOP_HASH_14(s), OOP_HASH_CHAR(s, 15))
#define OOP_HASH_16(s) OOP_HASH_STEP(OOP_HASH_15(s), OOP_HASH_CHAR(s, 16))
#define OOP_HASH_17(s) OOP_HASH_STEP(OOP_HASH_16(s), OOP_HASH_CHAR(s, 17))
#define OOP_HASH_18(s) OOP_HASH_STEP(OOP_HASH_17(s), OOP_HASH_CHAR(s, 18))
#define OOP_HASH_19(s) OOP_HASH_STEP(OOP_HASH_18(s), OOP_HASH_CHAR(s, 19))
#define OOP_HASH_20(s) OOP_HASH_STEP(OOP_HASH_19(s), OOP_HASH_CHAR(s, 20))
#define OOP_HASH_21(s) OOP_HASH_STEP(OOP_HASH_20(s), OOP_HASH_CHAR(s, 21))
#define OOP_HASH_22(s) OOP_HASH_STEP(OOP_HASH_21(s), OOP_HASH_CHAR(s, 22))
#define OOP_HASH_23(s) OOP_HASH_STEP(OOP_HASH_22(s), OOP_HASH_CHAR(s, 23))
#define OOP_HASH_24(s) OOP_HASH_STEP(OOP_HASH_23(s), OOP_HASH_CHAR(s, 24))
#define OOP_HASH_25(s) OOP_HASH_STEP(OOP_HASH_24(s), OOP_HASH_CHAR(s, 25))
#define OOP_HASH_26(s) OOP_HASH_STEP(OOP_HASH_25(s), OOP_HASH_CHAR(s, 26))
#define OOP_HASH_27(s) OOP_HASH_STEP(OOP_HASH_26(s), OOP_HASH_CHAR(s, 27))
#define OOP_HASH_28(s) OOP_HASH_STEP(OOP_HASH_27(s), OOP_HASH_CHAR(s, 28))
#define OOP_HASH_29(s) OOP_HASH_STEP(OOP_HASH_28(s), OOP_HASH_CHAR(s, 29))
#define OOP_HASH_30(s) OOP_HASH_STEP(OOP_HASH_29(s), OOP_HASH_CHAR(s, 30))
#define OOP_HASH_31(s) OOP_HASH_STEP(OOP_HASH_30(s), OOP_HASH_CHAR(s, 31))
#define OOP_HASH_32(s) OOP_HASH_STEP(OOP_HASH_31(s), OOP_HASH_CHAR(s, 32))
#define OOP_HASH_33(s) OOP_HASH_STEP(OOP_HASH_32(s), OOP_HASH_CHAR(s, 33))
#define OOP_HASH_34(s) OOP_HASH_STEP(OOP_HASH_33(s), OOP_HASH_CHAR(s, 34))
#define OOP_HASH_35(s) OOP_HASH_STEP(OOP_HASH_34(s), OOP_HASH_CHAR(s, 35))
#define OOP_HASH_36(s) OOP_HASH_STEP(OOP_HASH_35(s), OOP_HASH_CHAR(s, 36))
#define OOP_HASH_37(s) OOP_HASH_STEP(OOP_HASH_36(s), OOP_HASH_CHAR(s, 37))
#define OOP_HASH_38(s) OOP_HASH_STEP(OOP_HASH_37(s), OOP_HASH_CHAR(s, 38))
#define OOP_HASH_39(s) OOP_HASH_STEP(OOP_HASH_38(s), OOP_HASH_CHAR(s, 39))
#define OOP_HASH_40(s) OOP_HASH_STEP(OOP_HASH_39(s), OOP_HASH_CHAR(s, 40))
#define OOP_HASH_41(s) OOP_HASH_STEP(OOP_HASH_40(s), OOP_HASH_CHAR(s, 41))
#define OOP_HASH_42(s) OOP_HASH_STEP(OOP_HASH_41(s), OOP_HASH_CHAR(s, 42))
#define OOP_HASH_43(s) OOP_HASH_STEP(OOP_HASH_42(s), OOP_HASH_CHAR(s, 43))
#define OOP_HASH_44(s) OOP_HASH_STEP(OOP_HASH_43(s), OOP_HASH_CHAR(s, 44))
#define OOP_HASH_45(s) OOP_HASH_STEP(OOP_HASH_44(s), OOP_HASH_CHAR(s, 45))
#define OOP_HASH_46(s) OOP_HASH_STEP(OOP_HASH_45(s), OOP_HASH_CHAR(s, 46))
#define OOP_HASH_47(s) OOP_HASH_STEP(OOP_HASH_46(s), OOP_HASH_CHAR(s, 47))
#define OOP_HASH_48(s) OOP_HASH_STEP(OOP_HASH_47(s), OOP_HASH_CHAR(s, 48))
#define OOP_HASH_49(s) OOP_HASH_STEP(OOP_HASH_48(s), OOP_HASH_CHAR(s, 49))
#define OOP_HASH_50(s) OOP_HASH_STEP(OOP_HASH_49(s), OOP_HASH_CHAR(s, 50))
#define OOP_HASH_51(s) OOP_HASH_STEP(OOP_HASH_50(s), OOP_HASH_CHAR(s, 51))
#define OOP_HASH_52(s) OOP_HASH_STEP(OOP_HASH_51(s), OOP_HASH_CHAR(s, 52))
#define OOP_HASH_53(s) OOP_HASH_STEP(OOP_HASH_52(s), OOP_HASH_CHAR(s, 53))
#define OOP_HASH_54(s) OOP_HASH_STEP(OOP_HASH_53(s), OOP_HASH_CHAR(s, 54))
#define OOP_HASH_55(s) OOP_HASH_STEP(OOP_HASH_54(s), OOP_HASH_CHAR(s, 55))
#define OOP_HASH_56(s) OOP_HASH_STEP(OOP_HASH_55(s), OOP_HASH_CHAR(s, 56))
#define OOP_HASH_57(s) OOP_HASH_STEP(OOP_HASH_56(s), OOP_HASH_CHAR(s, 57))
#define OOP_HASH_58(s) OOP_HASH_STEP(OOP_HASH_57(s), OOP_HASH_CHAR(s, 58))
#define OOP_HASH_59(s) OOP_HASH_STEP(OOP_HASH_58(s), OOP_HASH_CHAR(s, 59))
#define OOP_HASH_60(s) OOP_HASH_STEP(OOP_HASH_59(s), OOP_HASH_CHAR(s, 60))
#define OOP_HASH_61(s) OOP_HASH_STEP(OOP_HASH_60(s), OOP_HASH_CHAR(s, 61))
#define OOP_HASH_62(s) OOP_HASH_STEP(OOP_HASH_61(s), OOP_HASH_CHAR(s, 62))
#define OOP_HASH_63(s) OOP_HASH_STEP(OOP_HASH_62(s), OOP_HASH_CHAR(s, 63))
#define OOP_HASH_64(s) OOP_HASH_STEP(OOP_HASH_63(s), OOP_HASH_CHAR(s, 64))

#define OOP_IFACE_ID(InterfaceName) ((uintptr_t)OOP_HASH_64(#InterfaceName))

#define OOP_IFACE_SENTINEL(InterfaceName) /* hash mode: no linker sentinel */

typedef struct OOP_IFaceSlot {
    uintptr_t id;    // hash of the interface name
    void*     impl;  // heap-allocated interface struct (NULL = empty bucket)
} OOP_IFaceSlot;

typedef struct OOP_VTable {
    OOP_IFaceSlot* slots;  // open-addressed, cap = mask + 1 (power of two)
    size_t mask;           // cap - 1, for indexing
    size_t nslots;         // number of registered interfaces
    bool   isInit;         // has OOP_VTableInitializer_##ClassName() been called?
} OOP_VTable;

// Non-fatal lookup: returns a pointer to the vtable slot, or NULL when the
// interface id is absent. One bucket probe for the common case.
static inline void** OOP_vtable_find(OOP_VTable* vt, uintptr_t key) {
    OOP_IFaceSlot* s = vt->slots;
    if (s == NULL) return NULL;
    size_t idx = (size_t)key & vt->mask;
    for (;;) {
        if (s[idx].id == key) return &s[idx].impl;   // hit
        if (s[idx].impl == NULL) return NULL;        // empty bucket -> absent
        idx = (idx + 1) & vt->mask;                  // probe next
    }
}

// Non-fatal lookup of the implementation itself (void*), or NULL.
static inline void* OOP_vtable_get(OOP_VTable* vt, uintptr_t key) {
    void** slot = OOP_vtable_find(vt, key);
    return slot ? *slot : NULL;
}

// Allocation path for IMPLEMENT; aborts on failure (fail-fast).
OOP_PUBDEF void** OOP_vtable_put(OOP_VTable* vt, uintptr_t key);

#else // OOP_IFACE_ID_MODE == OOP_IFACE_ID_MODE_OFFSET

// ---- Offset mode ----
// Requires a GNU-compatible linker (GNU ld/gold/lld, i.e. gcc/clang) that
// defines the __start_/__stop_ symbols around orphan sections. Those two
// symbols keep the __ prefix on purpose: the linker synthesizes them with
// exactly these names (part of the GNU ld ABI).

extern unsigned char __start_oop_ifaces[];  // linker-provided
extern unsigned char __stop_oop_ifaces[];   // linker-provided

#define OOP_IFACE_SENTINEL(Name) \
    __attribute__((weak, section("oop_ifaces"))) unsigned char oop_iface_##Name = 0;

#define OOP_IFACE_ID(InterfaceName) \
    ((uintptr_t)(&oop_iface_##InterfaceName - __start_oop_ifaces))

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

#endif

// ================= CONSTRUCTIONS =================

typedef struct Object Object;

#define CLASS(ClassName)                                               \
    extern OOP_VTable OOP_VTable_##ClassName;                          \
    extern void OOP_VTableInitializer_##ClassName(OOP_VTable* oop_vt); \
    typedef struct ClassName

#define INTERFACE(InterfaceName)      \
    OOP_IFACE_SENTINEL(InterfaceName) \
    typedef struct InterfaceName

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

#if OOP_IFACE_ID_MODE == OOP_IFACE_ID_MODE_HASH

OOP_PUBDEF void** OOP_vtable_put(OOP_VTable* vt, uintptr_t key) {
    if (vt->slots == NULL) { // first registration: cap 8, load <= 25%
        vt->mask = 7;
        vt->nslots = 0;
        vt->slots = OOP_CALLOC(vt->mask + 1, sizeof(OOP_IFaceSlot));
        if (vt->slots == NULL)
            OOP_FATAL("OOP_vtable_put: out of memory (%zu slots)", vt->mask + 1);
    }
    if (vt->nslots * 4 >= vt->mask + 1) { // grow + full rehash (init-time only)
        OOP_IFaceSlot* os = vt->slots;
        size_t ncap = (vt->mask + 1) * 2;
        OOP_IFaceSlot* ns = OOP_CALLOC(ncap, sizeof(OOP_IFaceSlot));
        if (ns == NULL)
            OOP_FATAL("OOP_vtable_put: out of memory (%zu slots)", ncap);
        size_t nmask = ncap - 1;
        for (size_t i = 0; i < vt->mask + 1; i++) {
            if (os[i].impl == NULL) continue;
            OOP_IFaceSlot* bucket = ns + ((size_t)os[i].id & nmask);
            while (bucket->impl != NULL) bucket = ns + ((bucket - ns + 1) & nmask);
            *bucket = os[i];
        }
        OOP_FREE(os);
        vt->slots = ns;
        vt->mask = nmask;
    }
    // find the bucket: existing key or first empty slot
    OOP_IFaceSlot* bucket = vt->slots + ((size_t)key & vt->mask);
    while (bucket->impl != NULL && bucket->id != key)
        bucket = vt->slots + ((size_t)(bucket - vt->slots + 1) & vt->mask);
    if (bucket->impl == NULL) { // new entry
        bucket->id = key;
        vt->nslots++;
    }
    return &bucket->impl;
}

#else // OOP_IFACE_ID_MODE == OOP_IFACE_ID_MODE_OFFSET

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

#endif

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