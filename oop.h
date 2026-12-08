/*
 * oop.h — single-header OOP for GNU C23 (gcc only).
 *
 *   #define OOP_IMPLEMENTATION   // in exactly one TU (or build it as liboop.so)
 *   #include "oop.h"
 *
 * Class tables are built once (lazily, on first use) and are immutable after
 * that. Not thread-safe: build/construct before sharing between threads.
 */
#ifndef OOP_H
#define OOP_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifndef __GNUC__
#error "oop.h requires GCC (GNU C23)"
#endif

#define OOP_UNUSED       __attribute__((unused))
#define OOP_COLD         __attribute__((cold))
#define OOP_NORETURN     _Noreturn
#define OOP_MAY_ALIAS    __attribute__((may_alias))
#define OOP_PRINTF(f, a) __attribute__((format(printf, f, a)))
#define OOP_INLINE       static inline __attribute__((always_inline))

/* ============================== PANIC ==============================
 * OOP_PANIC(...)  — printf-like, must not return. Override freely.
 * OOP_ASSERT(cond, ...) — dispatch/precondition checks; override, or compile
 * out with OOP_NDEBUG. OOP_CHECK is internal and always on.
 * oop_panic_hook lets you intercept at runtime (longjmp, logging, tests).
 */
OOP_NORETURN OOP_COLD OOP_PRINTF(4, 5)
void oop_panic_default(const char* file, int line, const char* func,
                       const char* fmt, ...);

extern void (*oop_panic_hook)(const char* msg);

#ifndef OOP_PANIC
#define OOP_PANIC(...) \
    oop_panic_default(__FILE__, __LINE__, __func__, __VA_ARGS__)
#endif

#ifndef OOP_ASSERT
#  ifdef OOP_NDEBUG
#    define OOP_ASSERT(cond, ...) ((void)0)
#  else
#    define OOP_ASSERT(cond, ...) \
        do { if (!(cond)) OOP_PANIC(__VA_ARGS__); } while (0)
#  endif
#endif

#define OOP_CHECK(cond, ...) \
    do { if (!(cond)) OOP_PANIC(__VA_ARGS__); } while (0)

/* ============================== TYPES ============================== */

/* Generic function pointer. Any method pointer round-trips through it. */
typedef void (*OOP_Fn)(void);

/* may_alias: a block of slots is read through an interface-struct lvalue. */
typedef OOP_Fn OOP_Slot OOP_MAY_ALIAS;

typedef struct OOP_Class    OOP_Class;
typedef struct OOP_ClassDef OOP_ClassDef;

/* Per-class, one allocation, immutable once built. */
struct OOP_Class {
    const char*      name;
    size_t           size;
    const OOP_Class* parent;
    size_t           nslots;
    OOP_Slot         slots[];   /* [marker][m0][m1]... per interface block */
};

/* Per-class link-time symbol; drives lazy building. */
struct OOP_ClassDef {
    void (*init)(OOP_ClassDef* oop_cls);
    const char* name;
    size_t      size;
    OOP_Class*  table;
    unsigned    state;          /* 0 = empty, 1 = building, 2 = ready */
    bool        touched;        /* any IMPLEMENT() seen (PARENT must precede) */
};

/* ============================ RUNTIME ============================== */
/* One per program: build this TU as liboop.so and link everything against it. */
size_t     oop_iface_register(const char* name, size_t nmethods);
OOP_Class* oop_class_ready(OOP_ClassDef* d);
void       oop_class_link(OOP_ClassDef* d, OOP_ClassDef* parent);
OOP_Slot*  oop_class_iface(OOP_ClassDef* d, size_t base, size_t nmethods);
void*      oop_alloc(size_t size);   /* zeroed, panics on OOM */
void       oop_free(void* p);

OOP_INLINE OOP_Class* oop_ready(OOP_ClassDef* d) {
    return d->state == 2 ? d->table : oop_class_ready(d);
}

/* Block layout: slots[base] = presence marker, methods at base + 1 + k. */
OOP_INLINE const OOP_Slot* oop_lookup(const OOP_Class* c, size_t base, size_t n) {
    if (base + n + 1 > c->nslots || c->slots[base] == NULL) return NULL;
    return &c->slots[base + 1];
}

/* ============================= DECLARATION ============================= */

#define OOP_CLASS(Class)              \
    extern OOP_ClassDef OOP_class_##Class; \
    typedef struct Class

#define OOP_INTERFACE(Iface)          \
    static size_t oop_ibase_##Iface OOP_UNUSED = SIZE_MAX; \
    typedef struct Iface

#define OOP_CONSTRUCTOR(Class) void OOP_Constructor_##Class

#define OOP_NMETHODS(Iface) (sizeof(Iface) / sizeof(OOP_Slot))

/* Dense block id, cached per TU after the first use. */
#define OOP_IBASE(Iface)                                        \
    (oop_ibase_##Iface != SIZE_MAX                              \
        ? oop_ibase_##Iface                                     \
        : (oop_ibase_##Iface =                                  \
            oop_iface_register(#Iface, OOP_NMETHODS(Iface))))

/* ============================= DEFINITION ============================= */

/* VTABLE(Class) { PARENT(Parent); IMPLEMENT(Iface) = ...; }
 * PARENT() is optional (root class) and must come first. */
#define OOP_VTABLE(Class)                                            \
    static void oop_vtinit_##Class(OOP_ClassDef* oop_cls OOP_UNUSED);\
    OOP_ClassDef OOP_class_##Class = {                                \
        .init = oop_vtinit_##Class,                                   \
        .name = #Class,                                               \
        .size = sizeof(Class),                                        \
    };                                                                \
    static void oop_vtinit_##Class(OOP_ClassDef* oop_cls OOP_UNUSED)

#define OOP_PARENT(Parent) oop_class_link(oop_cls, &OOP_class_##Parent)

/* Writable interface block. Do not keep the pointer across another
 * IMPLEMENT(): the table may be reallocated while the class is built. */
#define OOP_IMPLEMENT(Iface) \
    ((Iface*)oop_class_iface(oop_cls, OOP_IBASE(Iface), OOP_NMETHODS(Iface)))

/* ============================= CONSTRUCTION ============================= */

#define OOP_CONSTRUCT(Class, self, ...) do {                          \
    Class* oop_self_ = (self);                                        \
    ((Object*)oop_self_)->cls = oop_ready(&OOP_class_##Class);         \
    OOP_Constructor_##Class(oop_self_ __VA_OPT__(,) __VA_ARGS__);     \
} while (0)

#define OOP_SUPER(Parent, self, ...) \
    OOP_Constructor_##Parent((Parent*)(self) __VA_OPT__(,) __VA_ARGS__)

#define OOP_NEW(Class, ...) __extension__({                           \
    Class* oop_new_ = (Class*)oop_alloc(sizeof(Class));                \
    OOP_CONSTRUCT(Class, oop_new_ __VA_OPT__(,) __VA_ARGS__);         \
    oop_new_;                                                          \
})

/* ============================== DISPATCH ============================== */

#define OOP_METHOD(obj, Iface) __extension__({                        \
    const Object* oop_o_ = (const Object*)(obj);                       \
    const OOP_Slot* oop_p_ =                                           \
        oop_lookup(oop_o_->cls, OOP_IBASE(Iface), OOP_NMETHODS(Iface)); \
    OOP_ASSERT(oop_p_ != NULL, "METHOD(%s): not implemented by %s",     \
               #Iface, oop_o_->cls->name);                             \
    (const Iface*)oop_p_;                                              \
})

/* Non-fatal: NULL when not implemented. */
#define OOP_TRY(obj, Iface) __extension__({                           \
    const Object* oop_o_ = (const Object*)(obj);                       \
    (const Iface*)oop_lookup(oop_o_->cls, OOP_IBASE(Iface),             \
                             OOP_NMETHODS(Iface));                     \
})

/* Base-class implementation, including inherited interfaces. */
#define OOP_SUPER_METHOD(Class, Iface) __extension__({                \
    const OOP_Class* oop_c_ = oop_ready(&OOP_class_##Class);            \
    const OOP_Slot* oop_p_ =                                           \
        oop_lookup(oop_c_, OOP_IBASE(Iface), OOP_NMETHODS(Iface));      \
    OOP_ASSERT(oop_p_ != NULL, "SUPER_METHOD(%s, %s): not implemented", \
               #Class, #Iface);                                        \
    (const Iface*)oop_p_;                                              \
})

#define OOP_SUPER_TRY(Class, Iface) __extension__({                   \
    const OOP_Class* oop_c_ = oop_ready(&OOP_class_##Class);            \
    (const Iface*)oop_lookup(oop_c_, OOP_IBASE(Iface),                  \
                             OOP_NMETHODS(Iface));                     \
})

/* =============================== RTTI =============================== */

#define OOP_IS(obj, Iface)      (OOP_TRY((obj), Iface) != NULL)
#define OOP_IS_A(obj, Class)    oop_is_a((const Object*)(obj), &OOP_class_##Class)
#define OOP_CLASS_NAME(obj)     (((const Object*)(obj))->cls->name)
#define OOP_SIZE(obj)           (((const Object*)(obj))->cls->size)

#define OOP_CAST(Class, obj) __extension__({                          \
    Object* oop_o_ = (Object*)(obj);                                   \
    OOP_ASSERT(oop_is_a(oop_o_, &OOP_class_##Class),                    \
               "CAST(%s): object is %s", #Class, oop_o_->cls->name);    \
    (Class*)oop_o_;                                                     \
})

/* =============================== BASE =============================== */

/* may_alias must precede the definition; after it gcc ignores the attribute.
 * Derived objects are accessed through Object* (first member). */
struct __attribute__((may_alias)) Object {
    const OOP_Class* cls;
};
typedef struct Object Object;

extern OOP_ClassDef OOP_class_Object;
OOP_CONSTRUCTOR(Object)(Object* self);

OOP_INTERFACE(IObject) {
    void (*Destructor)(Object* self);
    bool (*Equals)(Object* self, Object* other);
    /* snprintf semantics: returns the length the full string would have. */
    int  (*ToString)(Object* self, char* buf, size_t len);
} IObject;

#define OOP_DESTROY(obj) \
    OOP_METHOD((obj), IObject)->Destructor((Object*)(obj))

#define OOP_DELETE(obj) do {                                          \
    Object* oop_obj_ = (Object*)(obj);                                 \
    OOP_DESTROY(oop_obj_);                                             \
    oop_free(oop_obj_);                                                \
} while (0)

OOP_INLINE bool oop_is_a(const Object* o, const OOP_ClassDef* d) {
    for (const OOP_Class* c = o->cls; c; c = c->parent)
        if (c == d->table) return true;
    return false;
}

/* =========================== SHORT NAMES =========================== */
#ifndef OOP_NO_SHORT_NAMES
#define CLASS            OOP_CLASS
#define INTERFACE        OOP_INTERFACE
#define CONSTRUCTOR      OOP_CONSTRUCTOR
#define VTABLE           OOP_VTABLE
#define PARENT           OOP_PARENT
#define IMPLEMENT        OOP_IMPLEMENT
#define CONSTRUCT        OOP_CONSTRUCT
#define SUPER            OOP_SUPER
#define METHOD           OOP_METHOD
#define SUPER_METHOD     OOP_SUPER_METHOD
#define GET_VTABLE       OOP_TRY
#define GET_SUPER_VTABLE OOP_SUPER_TRY
#endif

/* ========================== IMPLEMENTATION ========================== */
#ifdef OOP_IMPLEMENTATION

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#ifndef OOP_MALLOC
#define OOP_MALLOC(sz)       malloc(sz)
#define OOP_CALLOC(n, sz)    calloc(n, sz)
#define OOP_REALLOC(p, sz)   realloc(p, sz)
#define OOP_FREE(p)          free(p)
#endif

void (*oop_panic_hook)(const char* msg) = NULL;

OOP_NORETURN OOP_COLD OOP_PRINTF(4, 5)
void oop_panic_default(const char* file, int line, const char* func,
                       const char* fmt, ...) {
    char msg[512];
    int n = snprintf(msg, sizeof msg, "%s:%d: %s: ", file, line, func);
    if (n < 0 || (size_t)n >= sizeof msg) n = 0;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg + n, sizeof msg - (size_t)n, fmt, ap);
    va_end(ap);
    if (oop_panic_hook) oop_panic_hook(msg);   /* may longjmp */
    fprintf(stderr, "%s\n", msg);
    abort();
}

void* oop_alloc(size_t size) {
    void* p = OOP_CALLOC(1, size);
    OOP_CHECK(p != NULL, "out of memory (%zu bytes)", size);
    return p;
}
void oop_free(void* p) { OOP_FREE(p); }

/* ---- interface registry: name -> contiguous block of slots ---- */
typedef struct { const char* name; size_t nmethods; size_t base; } OOP_IfaceRec;
static OOP_IfaceRec* oop_reg;
static size_t oop_reg_n, oop_reg_cap, oop_reg_slots;

size_t oop_iface_register(const char* name, size_t nmethods) {
    for (size_t i = 0; i < oop_reg_n; i++) {
        if (strcmp(oop_reg[i].name, name) != 0) continue;
        OOP_CHECK(oop_reg[i].nmethods == nmethods,
                  "interface %s redefined: %zu methods here, %zu elsewhere",
                  name, nmethods, oop_reg[i].nmethods);
        return oop_reg[i].base;
    }
    if (oop_reg_n == oop_reg_cap) {
        oop_reg_cap = oop_reg_cap ? oop_reg_cap * 2 : 16;
        OOP_IfaceRec* nr = OOP_REALLOC(oop_reg, oop_reg_cap * sizeof *nr);
        OOP_CHECK(nr != NULL, "registry OOM (%zu entries)", oop_reg_cap);
        oop_reg = nr;
    }
    size_t base = oop_reg_slots;
    oop_reg_slots += nmethods + 1;             /* +1: presence marker */
    oop_reg[oop_reg_n++] = (OOP_IfaceRec){ name, nmethods, base };
    return base;
}

/* ---- class table building ---- */
static void oop_iface_marker(void) {}

static OOP_Class* oop_class_new(const char* name, size_t size, size_t cap) {
    OOP_Class* c = OOP_MALLOC(sizeof(OOP_Class) + cap * sizeof(OOP_Slot));
    OOP_CHECK(c != NULL, "class %s: OOM (%zu slots)", name, cap);
    c->name = name; c->size = size; c->parent = NULL; c->nslots = cap;
    memset(c->slots, 0, cap * sizeof(OOP_Slot));
    return c;
}

static void oop_class_grow(OOP_ClassDef* d, size_t need) {
    OOP_Class* c = d->table;
    if (need <= c->nslots) return;
    size_t old = c->nslots;
    size_t cap = old * 2;
    if (cap < need) cap = need;
    OOP_Class* nc = OOP_REALLOC(c, sizeof(OOP_Class) + cap * sizeof(OOP_Slot));
    OOP_CHECK(nc != NULL, "class %s: OOM (%zu slots)", d->name, cap);
    memset(nc->slots + old, 0, (cap - old) * sizeof(OOP_Slot));
    nc->nslots = cap;
    d->table = nc;
}

OOP_Class* oop_class_ready(OOP_ClassDef* d) {
    if (d->state == 2) return d->table;
    OOP_CHECK(d->state == 0, "cyclic or re-entrant class init: %s", d->name);
    d->state = 1;
    d->table = oop_class_new(d->name, d->size, 8);
    d->init(d);
    d->state = 2;                              /* frozen from here on */
    return d->table;
}

void oop_class_link(OOP_ClassDef* d, OOP_ClassDef* parent) {
    OOP_CHECK(!d->touched, "%s: PARENT() must precede IMPLEMENT()", d->name);
    OOP_CHECK(d->table->parent == NULL, "%s: duplicate PARENT()", d->name);
    OOP_CHECK(parent != d, "%s: cannot inherit from itself", d->name);
    OOP_Class* p = oop_class_ready(parent);
    oop_class_grow(d, p->nslots);
    memcpy(d->table->slots, p->slots, p->nslots * sizeof(OOP_Slot));
    d->table->parent = p;
}

OOP_Slot* oop_class_iface(OOP_ClassDef* d, size_t base, size_t nmethods) {
    oop_class_grow(d, base + nmethods + 1);
    d->table->slots[base] = (OOP_Slot)oop_iface_marker;
    d->touched = true;
    return &d->table->slots[base + 1];
}

/* ---- Object ---- */
static void ObjectDestructor(Object* self) { (void)self; }
static bool ObjectEquals(Object* self, Object* other) { return self == other; }
static int  ObjectToString(Object* self, char* buf, size_t len) {
    return snprintf(buf, len, "%s@%p", self->cls->name, (void*)self);
}

OOP_CONSTRUCTOR(Object)(Object* self) { (void)self; }

OOP_VTABLE(Object) {
    *OOP_IMPLEMENT(IObject) = (IObject){
        .Destructor = ObjectDestructor,
        .Equals     = ObjectEquals,
        .ToString   = ObjectToString,
    };
}

#endif /* OOP_IMPLEMENTATION */
#endif /* OOP_H */