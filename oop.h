#ifndef _OOP_H
#define _OOP_H

#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <stdbool.h>

// ================= HT =================

#define __OOP_IFACE_OFF ((sizeof(int) + sizeof(void*) - 1) & ~(sizeof(void*) - 1))

typedef struct __VTableItem {
    int key;
    char iface[];
} __VTableItem;

typedef struct __VTableByInterface {
    __VTableItem* items;
    size_t itemSize;
    int    mask;   // capacity - 1 (capacity всегда степень 2)
    int    count;
    unsigned int seed;
    bool isInit;
} __VTableByInterface;

// MurmurHash3 32-bit finalizer
static inline unsigned int __OOP_vtable_hash(int key, unsigned int seed) {
    unsigned int h = (unsigned int)key ^ seed;
    h ^= h >> 16;
    h *= 0x85ebca6b;
    h ^= h >> 13;
    h *= 0xc2b2ae35;
    h ^= h >> 16;
    return h;
}

static inline void* __OOP_vtable_find(__VTableByInterface* vt, int key) {
    if (__builtin_expect(!vt->items, 0)) return NULL;

    int i = __OOP_vtable_hash(key, vt->seed) & vt->mask;
    __VTableItem* item = (__VTableItem*)((char*)vt->items + i * vt->itemSize);
    if (__builtin_expect(item->key == key, 1)) return (char*)item + __OOP_IFACE_OFF;
    return NULL;
}

void* __OOP_vtable_put(__VTableByInterface* vt, int key, size_t iface_size);

// ================= CONSTRUCTIONS =================

#define __OOP_TOKEN_CONCAT(a, b) a##b

typedef struct Object Object;

#define CLASS(ClassName)                                                                               \
    extern __VTableByInterface __OOP_TOKEN_CONCAT(__VTable_, ClassName);                               \
    extern void __OOP_TOKEN_CONCAT(__VTableInitializer_, ClassName)(__VTableByInterface* __vtablesHt); \
    typedef struct ClassName

#define INTERFACE(InterfaceName)                                                \
    enum { __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName) = __COUNTER__ + 1 }; \
    typedef struct InterfaceName

#define CONSTRUCTOR(ClassName) void __OOP_TOKEN_CONCAT(__Constructor_, ClassName)

#define VTABLE(ClassName)                                                    \
    __VTableByInterface __OOP_TOKEN_CONCAT(__VTable_, ClassName) = {0};      \
    void __OOP_TOKEN_CONCAT(__VTableInitializer_, ClassName)(__VTableByInterface* __vtablesHt)

// ================= INTERFACE =================

#define CONSTRUCT(ClassName, self, ...) do {                              \
    Object *__super = (Object *)(self);                                   \
    __super->vTable = &__OOP_TOKEN_CONCAT(__VTable_, ClassName);          \
    __super->size = sizeof(ClassName);                                    \
    __OOP_TOKEN_CONCAT(__Constructor_, ClassName)((self), ##__VA_ARGS__); \
    __OOP_TOKEN_CONCAT(__VTable_, ClassName).isInit = true;               \
} while(0)

#define SETUP_VTABLE(ClassName, self) do {                                                              \
    if (!__OOP_TOKEN_CONCAT(__VTable_, ClassName).isInit) {                                             \
        __OOP_TOKEN_CONCAT(__VTableInitializer_, ClassName)(&__OOP_TOKEN_CONCAT(__VTable_, ClassName)); \
        __OOP_TOKEN_CONCAT(__VTable_, ClassName).isInit = true;                                         \
    }                                                                                                   \
    if(!((Object*)(self))->vTable->isInit)                                                              \
        __OOP_TOKEN_CONCAT(__VTableInitializer_, ClassName)(((Object*)(self))->vTable);                 \
} while(0)

#define SUPER(ClassName, ParentClassName, self, ...) do {                                         \
    __OOP_TOKEN_CONCAT(__Constructor_, ParentClassName)((ParentClassName*)(self), ##__VA_ARGS__); \
    if(!((Object*)(self))->vTable->isInit)                                                        \
        SETUP_VTABLE(ClassName, self);                                                            \
} while(0)

#define IMPLEMENT(InterfaceName) __extension__({                                                                      \
    void* __iface = __OOP_vtable_find(__vtablesHt, __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName));                  \
    if (__iface == NULL) {                                                                                            \
        __iface = __OOP_vtable_put(__vtablesHt, __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName), sizeof(InterfaceName)); \
    }                                                                                                                 \
    (InterfaceName*)__iface;                                                                                          \
})

#define METHOD(Obj, InterfaceName) __extension__({                                                                  \
    void* __iface = __OOP_vtable_find(((Object*)(Obj))->vTable, __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName));    \
    if (__iface == NULL) {                                                                                          \
        fprintf(stderr, "%s:%d FATAL: METHOD(%s) not implemented\n", __FILE__, __LINE__, #InterfaceName);           \
        abort();                                                                                                    \
    }                                                                                                               \
    (InterfaceName*)__iface;                                                                                        \
})

#define SUPER_METHOD(ClassName, InterfaceName) __extension__({                                                                       \
    void* __iface = __OOP_vtable_find(&__OOP_TOKEN_CONCAT(__VTable_, ClassName), __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName));   \
    if (__iface == NULL) {                                                                                                          \
        fprintf(stderr, "%s:%d FATAL: SUPER_METHOD(%s, %s) not implemented\n", __FILE__, __LINE__, #ClassName, #InterfaceName);    \
        abort();                                                                                                                     \
    }                                                                                                                                \
    (InterfaceName*)__iface;                                                                                                         \
})

#define GET_VTABLE(Obj, InterfaceName) __OOP_vtable_find(((Object*)(Obj))->vTable, __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName))

#define GET_SUPER_VTABLE(ClassName, InterfaceName) __OOP_vtable_find(&__OOP_TOKEN_CONCAT(__VTable_, ClassName), __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName))

// ================= BASE =================

#define ObjectFields __VTableByInterface *vTable; size_t size;
CLASS(Object) { ObjectFields } Object;

INTERFACE(IObject) {
    void (*Destructor)(Object*);
    int  (*Equals)(Object*, Object*);
    int  (*ToString)(Object*, char* buf, size_t len);
} IObject;

CONSTRUCTOR(Object)(Object *obj);

#ifdef OOP_IMPLEMENTATION

#ifndef OOP_VTABLE_SIZE
#define OOP_VTABLE_SIZE 16
#endif

void* __OOP_vtable_put(__VTableByInterface* vt, int key, size_t iface_size) {
    void* existing = __OOP_vtable_find(vt, key);
    if (existing) return existing;

    if (__builtin_expect(!vt->items, 0)) {
        vt->mask = OOP_VTABLE_SIZE - 1;
        vt->itemSize = __OOP_IFACE_OFF + iface_size;
        vt->items = calloc(OOP_VTABLE_SIZE, vt->itemSize);
        if (!vt->items) {
            fprintf(stderr, "__OOP_vtable_put calloc err: %s\n", strerror(errno));
            abort();
        }
        vt->count = 0;
        vt->seed = 0;
    }

    int old_cap = vt->mask + 1;
    size_t old_item_size = vt->itemSize;
    char* old_items = (char*)vt->items;

    if (vt->count * 2 > vt->mask)
        vt->mask = old_cap * 2 - 1;

    size_t new_item_size = __OOP_IFACE_OFF + iface_size;
    if (new_item_size > vt->itemSize)
        vt->itemSize = new_item_size;

    while (1) {
        int cap = vt->mask + 1;
        char* new_items = calloc(cap, vt->itemSize);
        if (!new_items) {
            fprintf(stderr, "__OOP_vtable_put calloc err: %s\n", strerror(errno));
            abort();
        }

        bool ok = true;
        for (int i = 0; i < old_cap && ok; i++) {
            __VTableItem* old = (__VTableItem*)(old_items + i * old_item_size);
            if (!old->key) continue;
            int idx = __OOP_vtable_hash(old->key, vt->seed) & vt->mask;
            __VTableItem* dst = (__VTableItem*)(new_items + idx * vt->itemSize);
            if (dst->key) { ok = false; break; }
            memcpy(dst, old, old_item_size);
        }

        if (ok) {
            int idx = __OOP_vtable_hash(key, vt->seed) & vt->mask;
            __VTableItem* dst = (__VTableItem*)(new_items + idx * vt->itemSize);
            if (!dst->key) {
                dst->key = key;
                memset((char*)dst + __OOP_IFACE_OFF, 0, iface_size);
                vt->items = (__VTableItem*)new_items;
                free(old_items);
                vt->count++;
                return (char*)dst + __OOP_IFACE_OFF;
            }
        }

        free(new_items);
        vt->seed++;
    }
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