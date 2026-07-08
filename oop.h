#ifndef _OOP_H
#define _OOP_H

#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>

#define TOKEN_CONCAT(a, b) a##b

#ifndef OOP_VTABLE_SIZE
#define OOP_VTABLE_SIZE 4
#endif

typedef struct {
    int    key;
    void*  iface;
} VTableEntry;

typedef struct {
    VTableEntry* entries;
    int          capacity;
    int          count;
} VTableByInterface;

static inline void** vtable_find(VTableByInterface* vt, int key) {
    if (!vt->entries) return NULL;
    for (int i = key % vt->capacity; vt->entries[i].key; i = (i + 1) % vt->capacity)
        if (vt->entries[i].key == key) return &vt->entries[i].iface;
    return NULL;
}

void** vtable_put(VTableByInterface* vt, int key);

#define CLASS(ClassName) \
    typedef struct ClassName

#define INTERFACE(InterfaceName)                                          \
    enum { TOKEN_CONCAT(__INTERFACE_, InterfaceName) = __COUNTER__ + 1 }; \
    typedef struct InterfaceName

#define CONSTRUCTOR(ClassName) \
    void TOKEN_CONCAT(__Constructor_, ClassName)

#define SUPER(ClassName, this, ...)                                                             \
    do {                                                                                        \
        extern int TOKEN_CONCAT(__VTableIsInit_, ClassName);                                    \
        if (TOKEN_CONCAT(__VTableIsInit_, ClassName) == 0) {                                    \
            void TOKEN_CONCAT(__VTableInitializer_, ClassName)(Object *) __attribute__((weak)); \
            extern VTableByInterface TOKEN_CONCAT(__VTable_, ClassName);                        \
            Object __obj = {.vTable = &TOKEN_CONCAT(__VTable_, ClassName)};                     \
            if (TOKEN_CONCAT(__VTableInitializer_, ClassName) != NULL)                          \
                TOKEN_CONCAT(__VTableInitializer_, ClassName)(&__obj);                          \
            TOKEN_CONCAT(__VTableIsInit_, ClassName) = 1;                                       \
        }                                                                                       \
        void TOKEN_CONCAT(__VTableInitializer_, ClassName)(Object *) __attribute__((weak));     \
        if (TOKEN_CONCAT(__VTableInitializer_, ClassName) != NULL)                              \
            TOKEN_CONCAT(__VTableInitializer_, ClassName)(this);                                \
        if (TOKEN_CONCAT(__Constructor_, ClassName) != NULL)                                    \
            TOKEN_CONCAT(__Constructor_, ClassName)((this), ##__VA_ARGS__);                     \
    } while (0);

#define VTABLE(ClassName)                                              \
    VTableByInterface TOKEN_CONCAT(__VTable_, ClassName) = {0};        \
    int TOKEN_CONCAT(__VTableIsInit_, ClassName) = 0;                  \
    void TOKEN_CONCAT(__VTableInitializer_, ClassName)(Object * __obj)

#define NEW(ClassName, ...) __extension__({                                                 \
    extern int TOKEN_CONCAT(__VTableIsInit_, ClassName);                                    \
    if (TOKEN_CONCAT(__VTableIsInit_, ClassName) == 0) {                                    \
        void TOKEN_CONCAT(__VTableInitializer_, ClassName)(Object *) __attribute__((weak)); \
        Object __obj = {.vTable = &TOKEN_CONCAT(__VTable_, ClassName)};                     \
        if (TOKEN_CONCAT(__VTableInitializer_, ClassName) != NULL)                          \
            TOKEN_CONCAT(__VTableInitializer_, ClassName)(&__obj);                          \
        TOKEN_CONCAT(__VTableIsInit_, ClassName) = 1;                                       \
    }                                                                                       \
    ClassName __val = {0};                                                                  \
    Object *__super = (Object *)&__val;                                                     \
    extern VTableByInterface TOKEN_CONCAT(__VTable_, ClassName);                            \
    __super->vTable = &TOKEN_CONCAT(__VTable_, ClassName);                                  \
    __super->size = sizeof(ClassName);                                                      \
    TOKEN_CONCAT(__Constructor_, ClassName)(__super, ##__VA_ARGS__);                        \
    if (TOKEN_CONCAT(__VTableInitializer_, ClassName) != NULL)                              \
        TOKEN_CONCAT(__VTableInitializer_, ClassName)(__super);                             \
    __val;                                                                                  \
})

#define METHOD(Obj, InterfaceName) __extension__({                              \
    void** __vtable = vtable_find(((Object*)(Obj))->vTable,                     \
        TOKEN_CONCAT(__INTERFACE_, InterfaceName));                             \
    if (__vtable == NULL) {                                                     \
        fprintf(stderr, "FATAL: METHOD(%s) not implemented\n", #InterfaceName); \
        abort();                                                                \
    }                                                                           \
    ((InterfaceName*)*__vtable);                                                \
})

#define SUPER_METHOD(ClassName, InterfaceName) __extension__({                                        \
    extern VTableByInterface TOKEN_CONCAT(__VTable_, ClassName);                                      \
    void** __vtable = vtable_find(&TOKEN_CONCAT(__VTable_, ClassName),                                \
        TOKEN_CONCAT(__INTERFACE_, InterfaceName));                                                   \
    if (__vtable == NULL) {                                                                           \
        fprintf(stderr, "FATAL: SUPER_METHOD(%s, %s) not implemented\n", #ClassName, #InterfaceName); \
        abort();                                                                                      \
    }                                                                                                 \
    ((InterfaceName*)*__vtable);                                                                      \
})

#define IMPLEMENT(InterfaceName) __extension__({                                                       \
    void** __vtable = vtable_find(((Object*)(__obj))->vTable,                                          \
        TOKEN_CONCAT(__INTERFACE_, InterfaceName));                                                    \
    if (__vtable == NULL) {                                                                            \
        __vtable = vtable_put(((Object*)(__obj))->vTable,                                              \
            TOKEN_CONCAT(__INTERFACE_, InterfaceName));                                                \
        *__vtable = malloc(sizeof(InterfaceName));                                                     \
        if (*__vtable == NULL) {                                                                       \
            fprintf(stderr, "IMPLEMENT(%s) malloc vtable err: %s\n", #InterfaceName, strerror(errno)); \
            abort();                                                                                   \
        }                                                                                              \
    }                                                                                                  \
    (InterfaceName*)*__vtable;                                                                         \
})

CLASS(Object) {
    VTableByInterface *vTable;
    size_t size;
} Object;

INTERFACE(IObject) {
    void (*Destructor)(Object*);
    int  (*Equals)(Object*, Object*);
    int  (*ToString)(Object*, char* buf, size_t len);
} IObject;

CONSTRUCTOR(Object)(Object *obj);

#ifdef OOP_IMPLEMENTATION

void** vtable_put(VTableByInterface* vt, int key) {
    if (!vt->entries) {
        vt->capacity = OOP_VTABLE_SIZE;
        vt->entries = calloc((size_t)vt->capacity, sizeof(VTableEntry));
        if (!vt->entries) { fprintf(stderr, "vtable_put calloc err: %s\n", strerror(errno)); abort(); }
        vt->count = 0;
    }

    if (vt->count * 2 >= vt->capacity) {
        int new_cap = vt->capacity * 2;
        VTableEntry* new_entries = calloc((size_t)new_cap, sizeof(VTableEntry));
        if (!new_entries) { fprintf(stderr, "vtable_put grow calloc err: %s\n", strerror(errno)); abort(); }
        for (int i = 0; i < vt->capacity; i++) {
            if (vt->entries[i].key) {
                int j = vt->entries[i].key % new_cap;
                while (new_entries[j].key) j = (j + 1) % new_cap;
                new_entries[j] = vt->entries[i];
            }
        }
        free(vt->entries);
        vt->entries = new_entries;
        vt->capacity = new_cap;
    }

    int i;
    for (i = key % vt->capacity; vt->entries[i].key; i = (i + 1) % vt->capacity)
        if (vt->entries[i].key == key) return &vt->entries[i].iface;
    vt->entries[i].key = key;
    vt->count++;
    return &vt->entries[i].iface;
}

static int ObjectEquals(Object* self, Object* obj) {
    if (self->size != obj->size || self->vTable != obj->vTable) return -1;
    return memcmp(self, obj, self->size);
}

static int ObjectToString(Object* self, char* buf, size_t len) {
    return snprintf(buf, len, "Object at %p (size=%zu)", (void*)self, self->size);
}

static void ObjectDestructor(Object *obj) {
    (void)obj;
    puts("DESTRUCTOR(Object)");
}

CONSTRUCTOR(Object)(Object *obj) {
    (void)obj;
    puts("CONSTRUCTOR(Object)");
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
