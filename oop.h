#ifndef _OOP_H
#define _OOP_H

#undef HT_IMPLEMENTATION
#include "ht.h"
#include <stdlib.h>

#define TOKEN_CONCAT(a, b) a##b

#define CLASS(name)       \
typedef struct name

#define INTERFACE(name) \
    enum { TOKEN_CONCAT(__INTERFACE_, name) = __COUNTER__ }; \
    typedef struct name

typedef Ht(int, void*) HtVTableByInterface;

// int TOKEN_CONCAT(__ClassIsInit_, ClassName);
#define CONSTRUCTOR(ClassName) \
    HtVTableByInterface TOKEN_CONCAT(__VTable_, ClassName) = {0}; \
    void TOKEN_CONCAT(__Constructor, ClassName)

#define SUPER(ClassName, this, ...) do { \
    extern int TOKEN_CONCAT(__VTableIsInit_, ClassName); \
    if(TOKEN_CONCAT(__VTableIsInit_, ClassName) == 0) { \
        void TOKEN_CONCAT(__VTableInitializer, ClassName) (Object*) __attribute__((weak)); \
        Object __obj = { .vTable=&TOKEN_CONCAT(__VTable_, ClassName) }; \
        if(TOKEN_CONCAT(__VTableInitializer, ClassName)!=NULL) TOKEN_CONCAT(__VTableInitializer, ClassName)(&__obj); \
        TOKEN_CONCAT(__VTableIsInit_, ClassName) = 1; \
    } \
    if(TOKEN_CONCAT(__VTableInitializer, ClassName)!=NULL) TOKEN_CONCAT(__VTableInitializer, ClassName)(this); \
    void TOKEN_CONCAT(__Constructor, ClassName) (Object*, ...) __attribute__((weak)); \
    if(TOKEN_CONCAT(__Constructor, ClassName)!=NULL) TOKEN_CONCAT(__Constructor, ClassName)((this), ##__VA_ARGS__); \
} while (0);

#define VTABLE(ClassName) \
    int TOKEN_CONCAT(__VTableIsInit_, ClassName) = 0; \
    void TOKEN_CONCAT(__VTableInitializer, ClassName)

#define NEW(ClassName, ...) __extension__({\
    extern int TOKEN_CONCAT(__VTableIsInit_, ClassName); \
    if(TOKEN_CONCAT(__VTableIsInit_, ClassName) == 0) { \
        void TOKEN_CONCAT(__VTableInitializer, ClassName) (Object*) __attribute__((weak)); \
        Object __obj = { .vTable=&TOKEN_CONCAT(__VTable_, ClassName) }; \
        if(TOKEN_CONCAT(__VTableInitializer, ClassName)!=NULL) TOKEN_CONCAT(__VTableInitializer, ClassName)(&__obj); \
        TOKEN_CONCAT(__VTableIsInit_, ClassName) = 1; \
    } \
    ClassName __val = {0}; \
    Object* __super = (Object*)&__val; \
    extern HtVTableByInterface TOKEN_CONCAT(__VTable_, ClassName); \
    __super->vTable = &TOKEN_CONCAT(__VTable_, ClassName); \
    void TOKEN_CONCAT(__Constructor, ClassName) (Object*, ...) __attribute__((weak)); \
    if(TOKEN_CONCAT(__Constructor, ClassName)!=NULL) TOKEN_CONCAT(__Constructor, ClassName)(__super, ##__VA_ARGS__); \
    if(TOKEN_CONCAT(__VTableInitializer, ClassName)!=NULL) TOKEN_CONCAT(__VTableInitializer, ClassName)(__super); \
    __val; \
})

#define METHOD(Obj, InterfaceName) __extension__({ \
    HtVTableByInterface* vTableByInterface = ((Object*)(Obj))->vTable; \
    void** __vtable = ht_find(vTableByInterface, TOKEN_CONCAT(__INTERFACE_, InterfaceName)); \
    if(__vtable == NULL) { puts("__vtable == NULL"); abort(); } \
    ((InterfaceName*)*__vtable); \
})

#define SUPER_METHOD(ClassName, InterfaceName) __extension__({ \
    extern HtVTableByInterface TOKEN_CONCAT(__VTable_, ClassName); \
    HtVTableByInterface* vTableByInterface = & TOKEN_CONCAT(__VTable_, ClassName); \
    void** __vtable = ht_find(vTableByInterface, TOKEN_CONCAT(__INTERFACE_, InterfaceName)); \
    if(__vtable == NULL) { puts("__vtable == NULL"); abort(); } \
    ((InterfaceName*)*__vtable); \
})

#define IMPLIMENT(Obj, InterfaceName) __extension__({ \
    HtVTableByInterface* vTableByInterface = ((Object*)(Obj))->vTable; \
    void** __vtable = ht_find(vTableByInterface, TOKEN_CONCAT(__INTERFACE_, InterfaceName)); \
    if(__vtable == NULL) { \
        __vtable = ht_put(vTableByInterface, TOKEN_CONCAT(__INTERFACE_, InterfaceName)); \
        *__vtable = malloc(sizeof(InterfaceName)); \
    } \
    (InterfaceName*)*__vtable; \
})

CLASS(Object) {
    HtVTableByInterface* vTable;
} Object;

INTERFACE(IObject) {
    void (*Destructor)(Object*);
} IObject;

#ifdef OOP_IMPLEMENTATION

#include <stdio.h>

static void ObjectDestructor(Object* obj) {
    puts("DESTRUCTOR(Object)");
}

CONSTRUCTOR(Object)(Object* obj, ...) {
    puts("CONSTRUCTOR(Object)");
}

VTABLE(Object)(Object* obj) {
    *IMPLIMENT(obj, IObject) = (IObject){.Destructor=ObjectDestructor};
}

#endif

#endif