#ifndef _OOP_H
#define _OOP_H

#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>

#define __OOP_TOKEN_CONCAT(a, b) a##b

#ifndef OOP_VTABLE_SIZE
#define OOP_VTABLE_SIZE 16
#endif

typedef struct {
    int*   keys;
    void** ifaces;
    int    mask;   // capacity - 1 (capacity всегда степень 2)
    int    count;
} __VTableByInterface;

// MurmurHash3 32-bit finalizer
static inline unsigned int __OOP_vtable_hash(int key) {
    unsigned int h = (unsigned int)key;
    h ^= h >> 16;
    h *= 0x85ebca6b;
    h ^= h >> 13;
    h *= 0xc2b2ae35;
    h ^= h >> 16;
    return h;
}


static inline void** __OOP_vtable_find(__VTableByInterface* vt, int key) {
    if (__builtin_expect(!vt->keys, 0)) return NULL;

    int i = __OOP_vtable_hash(key) & vt->mask;
    while (vt->keys[i]) {
        if (vt->keys[i] == key) return &vt->ifaces[i];
        i = (i + 1) & vt->mask;
    }
    return NULL;
}

void** __OOP_vtable_put(__VTableByInterface* vt, int key);

#define CLASS(ClassName) \
    typedef struct ClassName

#define INTERFACE(InterfaceName)                                                \
    enum { __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName) = __COUNTER__ + 1 }; \
    typedef struct InterfaceName

#define CONSTRUCTOR(ClassName) \
    void __OOP_TOKEN_CONCAT(__Constructor_, ClassName)

#define SUPER(ClassName, self, ...)                                                                   \
    do {                                                                                              \
        extern int __OOP_TOKEN_CONCAT(__VTableIsInit_, ClassName);                                    \
        if (__OOP_TOKEN_CONCAT(__VTableIsInit_, ClassName) == 0) {                                    \
            void __OOP_TOKEN_CONCAT(__VTableInitializer_, ClassName)(Object *) __attribute__((weak)); \
            extern __VTableByInterface __OOP_TOKEN_CONCAT(__VTable_, ClassName);                      \
            Object __obj = {.vTable = &__OOP_TOKEN_CONCAT(__VTable_, ClassName)};                     \
            if (__OOP_TOKEN_CONCAT(__VTableInitializer_, ClassName) != NULL)                          \
                __OOP_TOKEN_CONCAT(__VTableInitializer_, ClassName)(&__obj);                          \
            __OOP_TOKEN_CONCAT(__VTableIsInit_, ClassName) = 1;                                       \
        }                                                                                             \
        void __OOP_TOKEN_CONCAT(__VTableInitializer_, ClassName)(Object *) __attribute__((weak));     \
        if (__OOP_TOKEN_CONCAT(__VTableInitializer_, ClassName) != NULL)                              \
            __OOP_TOKEN_CONCAT(__VTableInitializer_, ClassName)((Object*)(self));                     \
        if (__OOP_TOKEN_CONCAT(__Constructor_, ClassName) != NULL)                                    \
            __OOP_TOKEN_CONCAT(__Constructor_, ClassName)((Object*)(self), ##__VA_ARGS__);            \
    } while (0);

#define VTABLE(ClassName)                                                    \
    __VTableByInterface __OOP_TOKEN_CONCAT(__VTable_, ClassName) = {0};      \
    int __OOP_TOKEN_CONCAT(__VTableIsInit_, ClassName) = 0;                  \
    void __OOP_TOKEN_CONCAT(__VTableInitializer_, ClassName)(Object * __obj)

#define NEW(ClassName, ...) __extension__({                                                       \
    extern int __OOP_TOKEN_CONCAT(__VTableIsInit_, ClassName);                                    \
    if (__OOP_TOKEN_CONCAT(__VTableIsInit_, ClassName) == 0) {                                    \
        void __OOP_TOKEN_CONCAT(__VTableInitializer_, ClassName)(Object *) __attribute__((weak)); \
        Object __obj = {.vTable = &__OOP_TOKEN_CONCAT(__VTable_, ClassName)};                     \
        if (__OOP_TOKEN_CONCAT(__VTableInitializer_, ClassName) != NULL)                          \
            __OOP_TOKEN_CONCAT(__VTableInitializer_, ClassName)(&__obj);                          \
        __OOP_TOKEN_CONCAT(__VTableIsInit_, ClassName) = 1;                                       \
    }                                                                                             \
    ClassName __val = {0};                                                                        \
    Object *__super = (Object *)&__val;                                                           \
    extern __VTableByInterface __OOP_TOKEN_CONCAT(__VTable_, ClassName);                          \
    __super->vTable = &__OOP_TOKEN_CONCAT(__VTable_, ClassName);                                  \
    __super->size = sizeof(ClassName);                                                            \
    __OOP_TOKEN_CONCAT(__Constructor_, ClassName)(&__val, ##__VA_ARGS__);                         \
    if (__OOP_TOKEN_CONCAT(__VTableInitializer_, ClassName) != NULL)                              \
        __OOP_TOKEN_CONCAT(__VTableInitializer_, ClassName)(__super);                             \
    __val;                                                                                        \
})

#define METHOD(Obj, InterfaceName) __extension__({                              \
    void** __vtable = __OOP_vtable_find(((Object*)(Obj))->vTable,               \
        __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName));                       \
    if (__vtable == NULL) {                                                     \
        fprintf(stderr, "FATAL: METHOD(%s) not implemented\n", #InterfaceName); \
        abort();                                                                \
    }                                                                           \
    ((InterfaceName*)*__vtable);                                                \
})

#define CHECK_METHOD(Obj, InterfaceName) __OOP_vtable_find(((Object*)(Obj))->vTable, __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName))

#define SUPER_METHOD(ClassName, InterfaceName) __extension__({                                        \
    extern __VTableByInterface __OOP_TOKEN_CONCAT(__VTable_, ClassName);                              \
    void** __vtable = __OOP_vtable_find(&__OOP_TOKEN_CONCAT(__VTable_, ClassName),                    \
        __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName));                                             \
    if (__vtable == NULL) {                                                                           \
        fprintf(stderr, "FATAL: SUPER_METHOD(%s, %s) not implemented\n", #ClassName, #InterfaceName); \
        abort();                                                                                      \
    }                                                                                                 \
    ((InterfaceName*)*__vtable);                                                                      \
})

#define CHECK_SUPER_METHOD(ClassName, InterfaceName) __extension__({     \
    extern __VTableByInterface __OOP_TOKEN_CONCAT(__VTable_, ClassName); \
    __OOP_vtable_find(&__OOP_TOKEN_CONCAT(__VTable_, ClassName),         \
        __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName));                \
})


#define IMPLEMENT(InterfaceName) __extension__({                                                       \
    void** __vtable = __OOP_vtable_find(((Object*)(__obj))->vTable,                                    \
        __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName));                                              \
    if (__vtable == NULL) {                                                                            \
        __vtable = __OOP_vtable_put(((Object*)(__obj))->vTable,                                        \
            __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName));                                          \
        *__vtable = malloc(sizeof(InterfaceName));                                                     \
        if (*__vtable == NULL) {                                                                       \
            fprintf(stderr, "IMPLEMENT(%s) malloc vtable err: %s\n", #InterfaceName, strerror(errno)); \
            abort();                                                                                   \
        }                                                                                              \
    }                                                                                                  \
    (InterfaceName*)*__vtable;                                                                         \
})

#define ObjectFields __VTableByInterface *vTable; size_t size;
CLASS(Object) { ObjectFields } Object;

INTERFACE(IObject) {
    void (*Destructor)(Object*);
    int  (*Equals)(Object*, Object*);
    int  (*ToString)(Object*, char* buf, size_t len);
} IObject;

CONSTRUCTOR(Object)(Object *obj);

#ifdef OOP_IMPLEMENTATION

void** __OOP_vtable_put(__VTableByInterface* vt, int key) {
    if (__builtin_expect(!vt->keys, 0)) {
        int cap = OOP_VTABLE_SIZE;
        vt->mask = cap - 1;
        vt->keys = calloc(cap, sizeof(int));
        vt->ifaces = calloc(cap, sizeof(void*));
        if (!vt->keys || !vt->ifaces) { 
            fprintf(stderr, "__OOP_vtable_put calloc err: %s\n", strerror(errno)); 
            abort(); 
        }
        vt->count = 0;
    }

    // Load factor 50% (count * 2 >= capacity)
    if (vt->count * 2 > vt->mask) {
        int new_cap = (vt->mask + 1) * 2;
        int new_mask = new_cap - 1;
        int* new_keys = calloc(new_cap, sizeof(int));
        void** new_ifaces = calloc(new_cap, sizeof(void*));
        if (!new_keys || !new_ifaces) { 
            fprintf(stderr, "__OOP_vtable_put grow calloc err: %s\n", strerror(errno)); 
            abort(); 
        }

        int old_cap = vt->mask + 1;
        for (int i = 0; i < old_cap; i++) {
            if (vt->keys[i]) {
                int j = __OOP_vtable_hash(vt->keys[i]) & new_mask;
                while (new_keys[j]) j = (j + 1) & new_mask;
                new_keys[j] = vt->keys[i];
                new_ifaces[j] = vt->ifaces[i];
            }
        }
        free(vt->keys);
        free(vt->ifaces);
        vt->keys = new_keys;
        vt->ifaces = new_ifaces;
        vt->mask = new_mask;
    }

    int i = __OOP_vtable_hash(key) & vt->mask;
    while (vt->keys[i]) {
        if (vt->keys[i] == key) return &vt->ifaces[i];
        i = (i + 1) & vt->mask;
    }

    vt->keys[i] = key;
    vt->count++;
    return &vt->ifaces[i];
}

static int ObjectEquals(Object* self, Object* obj) {
    if (self->vTable != obj->vTable) return -1;
    return memcmp(self, obj, self->size);
}

static int ObjectToString(Object* self, char* buf, size_t len) {
    return snprintf(buf, len, "Object at %p (size=%zu) vtable: %p", (void*)self, self->size, self->vTable);
}

static void ObjectDestructor(Object *obj) { (void)obj; }

CONSTRUCTOR(Object)(Object *obj) { (void)obj; }

VTABLE(Object) {
    *IMPLEMENT(IObject) = (IObject){
        .Destructor = ObjectDestructor,
        .Equals     = ObjectEquals,
        .ToString   = ObjectToString,
    };
}

#endif

#endif
