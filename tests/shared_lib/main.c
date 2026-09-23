/* Shared-library client test: classes, constructors and vtables live in
 * libshape.so (tests/shared_lib/shape.c). Этот исполняемый файл НЕ содержит
 * OOP_IMPLEMENTATION — он линкуется с .so и диспетчеризует METHOD /
 * GET_VTABLE ЧЕРЕЗ границу .so/exe.
 *
 * Это работает потому, что id интерфейсов — FNV-1a 64 хеши имён
 * (OOP_IFACE_ID_MODE_HASH): одно и то же имя даёт один и тот же id в любой
 * единице трансляции и в обоих звеньях линковки. (В offset-режиме id — это
 * смещение в linker-секции одной единицы линковки, поэтому между .so и exe
 * они могут разойтись — см. README.)
 */
#include <stdio.h>
#include "shape.h"

/* Интерфейс, объявленный ТОЛЬКО в этом exe: ни один класс в .so его не
 * реализует, GET_VTABLE должен вернуть NULL. */
INTERFACE(ISecret) {
    void (*DoSecret)(Object* self);
} ISecret;

int main(void) {
    Rect r;
    Circle c;
    CONSTRUCT(Rect, &r, 2.0, 3.0);
    CONSTRUCT(Circle, &c, 1.0);

    /* разнородный массив Object* — диспетчеризация пересекает границу */
    Object* shapes[2] = { (Object*)&r, (Object*)&c };

    for (int i = 0; i < 2; i++)
        printf("shapes[%d].Area() = %.2f\n", i,
               METHOD(shapes[i], IShape)->Area(shapes[i]));

    /* IObject регистрируется базовым классом внутри библиотеки;
     * переопределённый ToString живёт в .so, а вызов — отсюда. */
    char buf[64];
    METHOD(&r, IObject)->ToString((Object*)&r, buf, sizeof buf);
    printf("%s\n", buf);

    /* проверки наличия: реализованный (в библиотеке) и посторонний (здесь) */
    printf("GET_VTABLE(&r, IShape)  = %p (expect non-NULL)\n",
           (void*)GET_VTABLE(&r, IShape));
    printf("GET_VTABLE(&r, ISecret) = %p (expect NULL)\n",
           (void*)GET_VTABLE(&r, ISecret));

    /* непрозрачный C API: heap-объекты полностью управляются в библиотеке */
    void* h = shape_new_rect(4.0, 5.0);
    if (h != NULL) {
        printf("opaque Rect area = %.2f\n", shape_area(h));
        shape_free(h);
    }

    return 0;
}