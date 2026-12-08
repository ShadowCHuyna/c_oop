/* Shared-library client test: classes, constructors and vtables live in
 * libshape.so (tests/shared_lib/shape.c), the runtime — interface registry
 * and base Object — in liboop.so (tests/shared_lib/runtime.c). Этот
 * исполняемый файл НЕ содержит OOP_IMPLEMENTATION — он линкуется с обеими
 * библиотеками и диспетчеризует METHOD / GET_VTABLE ЧЕРЕЗ границу .so/exe.
 *
 * Это работает потому, что id интерфейсов раздаёт единый на всю программу
 * реестр имён (oop_iface_register, живёт в liboop.so): какой бы TU ни
 * обратился к интерфейсу первым — он получает тот же id, что и все
 * остальные, поэтому диспетчеризация из exe и регистрация в .so всегда
 * согласованы. Никаких хешей имён, слабых символов и секций линкера.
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