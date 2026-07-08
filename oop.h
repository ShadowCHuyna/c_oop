#ifndef _OOP_H
#define _OOP_H

#include "ht.h"
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <string.h>

#define TOKEN_CONCAT(a, b) a##b

#define CLASS(ClassName) \
    typedef struct ClassName

#define INTERFACE(InterfaceName)                                      \
    enum { TOKEN_CONCAT(__INTERFACE_, InterfaceName) = __COUNTER__ }; \
    typedef struct InterfaceName

typedef Ht(int, void *) HtVTableByInterface;

#define CONSTRUCTOR(ClassName) \
    void TOKEN_CONCAT(__Constructor_, ClassName)

#define SUPER(ClassName, this, ...)                                                             \
    do {                                                                                        \
        extern int TOKEN_CONCAT(__VTableIsInit_, ClassName);                                    \
        if (TOKEN_CONCAT(__VTableIsInit_, ClassName) == 0) {                                    \
            void TOKEN_CONCAT(__VTableInitializer_, ClassName)(Object *) __attribute__((weak)); \
            extern HtVTableByInterface TOKEN_CONCAT(__VTable_, ClassName);                      \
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

#define VTABLE(ClassName)                                         \
    HtVTableByInterface TOKEN_CONCAT(__VTable_, ClassName) = {0}; \
    int TOKEN_CONCAT(__VTableIsInit_, ClassName) = 0;             \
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
    extern HtVTableByInterface TOKEN_CONCAT(__VTable_, ClassName);                          \
    __super->vTable = &TOKEN_CONCAT(__VTable_, ClassName);                                  \
    __super->size = sizeof(ClassName);                                                      \
    TOKEN_CONCAT(__Constructor_, ClassName)(__super, ##__VA_ARGS__);                        \
    if (TOKEN_CONCAT(__VTableInitializer_, ClassName) != NULL)                              \
        TOKEN_CONCAT(__VTableInitializer_, ClassName)(__super);                             \
    __val;                                                                                  \
})

#define METHOD(Obj, InterfaceName) __extension__({                                           \
    HtVTableByInterface *vTableByInterface = ((Object *)(Obj))->vTable;                      \
    void **__vtable = ht_find(vTableByInterface, TOKEN_CONCAT(__INTERFACE_, InterfaceName)); \
    if (__vtable == NULL) {                                                                  \
        fprintf(stderr, "__vtable == NULL");                                                 \
        abort();                                                                             \
    }                                                                                        \
    ((InterfaceName *)*__vtable);                                                            \
})

#define SUPER_METHOD(ClassName, InterfaceName) __extension__({                               \
    extern HtVTableByInterface TOKEN_CONCAT(__VTable_, ClassName);                           \
    HtVTableByInterface *vTableByInterface = &TOKEN_CONCAT(__VTable_, ClassName);            \
    void **__vtable = ht_find(vTableByInterface, TOKEN_CONCAT(__INTERFACE_, InterfaceName)); \
    if (__vtable == NULL) {                                                                  \
        fprintf(stderr, "__vtable == NULL");                                                 \
        abort();                                                                             \
    }                                                                                        \
    ((InterfaceName *)*__vtable);                                                            \
})

#define IMPLEMENT(InterfaceName) __extension__({                                                       \
    HtVTableByInterface *vTableByInterface = ((Object *)(__obj))->vTable;                              \
    void **__vtable = ht_find(vTableByInterface, TOKEN_CONCAT(__INTERFACE_, InterfaceName));           \
    if (__vtable == NULL) {                                                                            \
        __vtable = ht_put(vTableByInterface, TOKEN_CONCAT(__INTERFACE_, InterfaceName));               \
        *__vtable = malloc(sizeof(InterfaceName));                                                     \
        if(*__vtable == NULL) {                                                                        \
            fprintf(stderr, "IMPLEMENT(%s) malloc vtable err: %s\n", #InterfaceName, strerror(errno)); \
            abort();                                                                                   \
        }                                                                                              \
    }                                                                                                  \
    (InterfaceName *)*__vtable;                                                                        \
})

CLASS(Object) {
    HtVTableByInterface *vTable;
    size_t size;
} Object;

INTERFACE(IObject) {
    void (*Destructor)(Object*);
    int  (*Equals)(Object*, Object*);
    int  (*ToString)(Object*, char* buf, size_t len);
} IObject;

CONSTRUCTOR(Object)(Object *obj);

#ifdef OOP_IMPLEMENTATION

#include <stdio.h>
#include <string.h>

static int ObjectEquals(Object* self, Object* obj) {
    if (self->size != obj->size || self->vTable != obj->vTable) return -1;
    return memcmp(self, obj, self->size);
}

static int ObjectToString(Object* self, char* buf, size_t len) {
    return snprintf(buf, len, "Object at %p (size=%zu)", (void*)self, self->size);
}

static void ObjectDestructor(Object *obj) {
    puts("DESTRUCTOR(Object)");
}

CONSTRUCTOR(Object)(Object *obj) {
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