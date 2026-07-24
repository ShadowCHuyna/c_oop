#ifndef _OOP_H
#define _OOP_H

#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <stdbool.h>

#ifndef OOP_PUBDEF
    #define OOP_PUBDEF extern
#endif

#ifndef OOP_MALLOC
    #define OOP_MALLOC(sz)       malloc(sz)
    #define OOP_CALLOC(n, sz)    calloc(n, sz)
    #define OOP_REALLOC(ptr, sz) realloc(ptr, sz)
#endif

// ================= HT =================

typedef struct __VTableSlot {
    unsigned int* key;
    void** iface;
    size_t count;
    size_t capacity;
} __VTableSlot;

typedef struct __VTable {
    __VTableSlot* slots;
    unsigned int    mask;   // capacity - 1 (capacity всегда степень 2);
    size_t    count;
    bool isInit;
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

// MurmurHash3 32-bit finalizer
static inline unsigned int __OOP_vtable_hash(unsigned int key) {
    key ^= key >> 16;
    key *= 0x85ebca6b;
    key ^= key >> 13;
    key *= 0xc2b2ae35;
    key ^= key >> 16;
    return key;
}

static inline void** __OOP_vtable_find(__VTable* ht, unsigned int key) {
    if (!ht->slots) return NULL;
    
    int slot_i = __OOP_vtable_hash(key) & ht->mask;
    __VTableSlot* slot = &ht->slots[slot_i];
    for (size_t i = 0; i < slot->count; i++)
        if(slot->key[i] == key) return &slot->iface[i];
    return NULL;
}

OOP_PUBDEF void** __OOP_vtable_put(__VTable* ht, unsigned int key);

// ================= CONSTRUCTIONS =================

#define __OOP_TOKEN_CONCAT(a, b) a##b

typedef struct Object Object;

#define CLASS(ClassName)                                                                    \
    extern __VTable __OOP_TOKEN_CONCAT(__VTable_, ClassName);                               \
    extern void __OOP_TOKEN_CONCAT(__VTableInitializer_, ClassName)(__VTable* __vtablesHt); \
    typedef struct ClassName

#define INTERFACE(InterfaceName)                                                \
    enum { __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName) = __COUNTER__ + 1 }; \
    typedef struct InterfaceName

#define CONSTRUCTOR(ClassName) void __OOP_TOKEN_CONCAT(__Constructor_, ClassName)

#define VTABLE(ClassName)                                    \
    __VTable __OOP_TOKEN_CONCAT(__VTable_, ClassName) = {0}; \
    void __OOP_TOKEN_CONCAT(__VTableInitializer_, ClassName)(__VTable* __vtablesHt)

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

#define IMPLEMENT(InterfaceName) __extension__({                                                       \
    void** __vtable = __OOP_vtable_find(__vtablesHt, __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName)); \
    if (__vtable == NULL) {                                                                            \
        __vtable = __OOP_vtable_put(__vtablesHt, __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName));     \
        if(__vtable == NULL) {                                                                         \
            sprintf(OOP_strerror, "%s:%d IMPLEMENT(%s) vtable put err: %s\n",                          \
                         __FILE__, __LINE__, #InterfaceName, strerror(errno));                         \
            OOP_errno = OOP_VTABLE_IMPLEMENT_ERR;                                                      \
        } else {                                                                                       \
            *__vtable = OOP_MALLOC(sizeof(InterfaceName));                                             \
            if (*__vtable == NULL) {                                                                   \
                sprintf(OOP_strerror, "%s:%d IMPLEMENT(%s) malloc vtable err: %s\n",                   \
                            __FILE__, __LINE__, #InterfaceName, strerror(errno));                      \
                OOP_errno = OOP_VTABLE_IMPLEMENT_ERR;                                                  \
            }                                                                                          \
        }                                                                                              \
    }                                                                                                  \
    (InterfaceName*)*__vtable;                                                                         \
})

#define METHOD(Obj, InterfaceName) __extension__({                                                                  \
    void** __vtable = __OOP_vtable_find(((Object*)(Obj))->vTable, __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName)); \
    if (__vtable == NULL) {                                                                                         \
        sprintf(OOP_strerror, "%s:%d FATAL: METHOD(%s) not implemented\n", __FILE__, __LINE__, #InterfaceName);     \
        OOP_errno = OOP_METHOD_ERR;                                                                                 \
    }                                                                                                               \
    ((InterfaceName*)*__vtable);                                                                                    \
})

#define SUPER_METHOD(ClassName, InterfaceName) __extension__({                                                                        \
    void** __vtable = __OOP_vtable_find(&__OOP_TOKEN_CONCAT(__VTable_, ClassName), __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName));  \
    if (__vtable == NULL) {                                                                                                           \
        sprintf(OOP_strerror, "%s:%d FATAL: SUPER_METHOD(%s, %s) not implemented\n", __FILE__, __LINE__, #ClassName, #InterfaceName); \
        OOP_errno = OOP_METHOD_ERR;                                                                                                   \
    }                                                                                                                                 \
    ((InterfaceName*)*__vtable);                                                                                                      \
})

#define GET_VTABLE(Obj, InterfaceName) __OOP_vtable_find(((Object*)(Obj))->vTable, __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName))

#define GET_SUPER_VTABLE(ClassName, InterfaceName) __OOP_vtable_find(&__OOP_TOKEN_CONCAT(__VTable_, ClassName), __OOP_TOKEN_CONCAT(__INTERFACE_, InterfaceName))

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

#ifndef OOP_VTABLE_INITIAL_SIZE
    #define OOP_VTABLE_INITIAL_SIZE 16
#endif
#ifndef OOP_BUCKET_INITIAL_CAP
    #define OOP_BUCKET_INITIAL_CAP 4
#endif

enum OOP_ERRS OOP_errno = OOP_FINE;
char OOP_strerror[256] = {0};

OOP_PUBDEF void** __OOP_vtable_put(__VTable* ht, unsigned int key) {
    void** existing = __OOP_vtable_find(ht, key);
    if (existing) return existing;

    if (!ht->slots) {
        ht->mask = OOP_VTABLE_INITIAL_SIZE - 1;
        ht->slots = OOP_CALLOC(OOP_VTABLE_INITIAL_SIZE, sizeof(__VTableSlot));
        if (!ht->slots) {
            sprintf(OOP_strerror, "__OOP_vtable_put calloc err: %s\n", strerror(errno));
            OOP_errno = OOP_VTABLE_INIT_ERR;
            return NULL;
        }
        ht->count = 0;
    }

    int slot_i = __OOP_vtable_hash(key) & ht->mask;
    __VTableSlot* slot = &ht->slots[slot_i];

    if (slot->count == slot->capacity) {
        size_t new_cap = (slot->capacity == 0) ? OOP_BUCKET_INITIAL_CAP : slot->capacity * 2;
        
        unsigned int* new_keys = OOP_REALLOC(slot->key, new_cap * sizeof(unsigned int));
        void** new_iface = OOP_REALLOC(slot->iface, new_cap * sizeof(void*));
        
        if (!new_keys || !new_iface) {
            free(new_keys);
            free(new_iface);
            sprintf(OOP_strerror, "__OOP_vtable_put realloc err: %s\n", strerror(errno));
            OOP_errno = OOP_VTABLE_PUT_ERR;
            return NULL;
        }

        slot->key = new_keys;
        slot->iface = new_iface;
        slot->capacity = new_cap;
    }

    slot->key[slot->count] = key;
    slot->iface[slot->count] = NULL;
    slot->count++;
    ht->count++;

    return &slot->iface[slot->count - 1];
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