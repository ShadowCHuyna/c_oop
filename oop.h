#ifndef _OOP_H
#define _OOP_H

#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <stdbool.h>

// ================= HT =================

typedef struct __VTableByInterface {
    int*   keys;
    void** ifaces;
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

static inline void** __OOP_vtable_find(__VTableByInterface* vt, int key) {
    if (__builtin_expect(!vt->keys, 0)) return NULL;

    int i = __OOP_vtable_hash(key, vt->seed) & vt->mask;
    if (vt->keys[i] == key) return &vt->ifaces[i];
    return NULL;
}

void** __OOP_vtable_put(__VTableByInterface* vt, int key);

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
    void** __vtable = __OOP_vtable_find(__vtablesHt, __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName));                \
    if (__vtable == NULL) {                                                                                           \
        __vtable = __OOP_vtable_put(__vtablesHt, __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName));                    \
        *__vtable = malloc(sizeof(InterfaceName));                                                                    \
        if (*__vtable == NULL) {                                                                                      \
            fprintf(stderr, "%s:%d IMPLEMENT(%s) malloc vtable err: %s\n",                                            \
                         __FILE__, __LINE__, #InterfaceName, strerror(errno));                                        \
            abort();                                                                                                  \
        }                                                                                                             \
    }                                                                                                                 \
    (InterfaceName*)*__vtable;                                                                                        \
})

#define METHOD(Obj, InterfaceName) __extension__({                                                                  \
    void** __vtable = __OOP_vtable_find(((Object*)(Obj))->vTable, __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName)); \
    if (__vtable == NULL) {                                                                                         \
        fprintf(stderr, "%s:%d FATAL: METHOD(%s) not implemented\n", __FILE__, __LINE__, #InterfaceName);           \
        abort();                                                                                                    \
    }                                                                                                               \
    ((InterfaceName*)*__vtable);                                                                                    \
})

#define SUPER_METHOD(ClassName, InterfaceName) __extension__({                                                                       \
    void** __vtable = __OOP_vtable_find(&__OOP_TOKEN_CONCAT(__VTable_, ClassName), __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName)); \
    if (__vtable == NULL) {                                                                                                          \
        fprintf(stderr, "%s:%d FATAL: SUPER_METHOD(%s, %s) not implemented\n", __FILE__, __LINE__, #ClassName, #InterfaceName);      \
        abort();                                                                                                                     \
    }                                                                                                                                \
    ((InterfaceName*)*__vtable);                                                                                                     \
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

void** __OOP_vtable_put(__VTableByInterface* vt, int key) {
    void** existing = __OOP_vtable_find(vt, key);
    if (existing) return existing;

    if (__builtin_expect(!vt->keys, 0)) {
        vt->mask = OOP_VTABLE_SIZE - 1;
        vt->keys = calloc(OOP_VTABLE_SIZE, sizeof(int));
        vt->ifaces = calloc(OOP_VTABLE_SIZE, sizeof(void*));
        if (!vt->keys || !vt->ifaces) {
            fprintf(stderr, "__OOP_vtable_put calloc err: %s\n", strerror(errno));
            abort();
        }
        vt->count = 0;
        vt->seed = 0;
    }

    int old_count = vt->count;
    int* old_keys = vt->keys;
    void** old_ifaces = vt->ifaces;

    if (old_count * 2 > vt->mask)
        vt->mask = (vt->mask + 1) * 2 - 1;

    while (1) {
        int cap = vt->mask + 1;
        int* new_keys = calloc(cap, sizeof(int));
        void** new_ifaces = calloc(cap, sizeof(void*));
        if (!new_keys || !new_ifaces) {
            fprintf(stderr, "__OOP_vtable_put calloc err: %s\n", strerror(errno));
            abort();
        }

        bool ok = true;
        for (int i = 0; i < old_count && ok; i++) {
            int idx = __OOP_vtable_hash(old_keys[i], vt->seed) & vt->mask;
            if (new_keys[idx]) { ok = false; break; }
            new_keys[idx] = old_keys[i];
            new_ifaces[idx] = old_ifaces[i];
        }

        if (ok) {
            int idx = __OOP_vtable_hash(key, vt->seed) & vt->mask;
            if (!new_keys[idx]) {
                new_keys[idx] = key;
                free(old_keys);
                free(old_ifaces);
                vt->keys = new_keys;
                vt->ifaces = new_ifaces;
                vt->count = old_count + 1;
                return &vt->ifaces[idx];
            }
        }

        free(new_keys);
        free(new_ifaces);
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