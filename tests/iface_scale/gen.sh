#!/usr/bin/env bash
# Генератор однофайловой программы-бенчмарка с K интерфейсами (I0..I{K-1}).
#
# Класс AllIfaces реализует ВСЕ K интерфейсов,
# класс OneIface — только последний (юридически «дырявый» vtable).
#
# Программа замеряет три сценария диспетчеризации METHOD:
#   all->mid  — доступ к интерфейсу с id = K/2 у «плотного» vtable;
#   all->last — доступ к интерфейсу с максимальным id = K-1;
#   one->last — доступ к тому же интерфейсу у «разреженного» vtable.
#
# Ожидаемое поведение:
#   id интерфейсов раздаёт единый реестр (порядок регистрации), vtable класса —
#   динамический массив по id — диспетчеризация не зависит от K: одна проверка
#   диапазона + одно чтение массива. Число слотов nslots печатается для
#   контроля (ёмкость растёт степенями двойки, отсюда 8/16/…/1024).
#
# Usage: gen.sh K
set -euo pipefail
K=$1
MID=$((K / 2))
LAST=$((K - 1))

{
cat <<'HEAD'
#define _POSIX_C_SOURCE 199309L
#define OOP_IMPLEMENTATION
#include "oop.h"
#include <stdio.h>
#include <time.h>

HEAD
for ((i = 0; i < K; i++)); do
    printf 'INTERFACE(I%s) { int (*F%s)(Object*); } I%s;\n' "$i" "$i" "$i"
done
cat <<'HEAD'
CLASS(AllIfaces) { Object super; int val; } AllIfaces;
CLASS(OneIface)  { Object super; int val; } OneIface;

HEAD
for ((i = 0; i < K; i++)); do
    printf 'static int AllFn%s(Object* self) { return ((AllIfaces*)self)->val + %s; }\n' "$i" "$i"
done
printf 'static int OneFn%s(Object* self) { return ((OneIface*)self)->val + %s; }\n' "$LAST" "$((K + 7))"

cat <<'HEAD'
CONSTRUCTOR(AllIfaces)(AllIfaces* self, int v) { SUPER(Object, self); self->val = v; }
CONSTRUCTOR(OneIface)(OneIface* self, int v) { SUPER(Object, self); self->val = v; }

VTABLE(AllIfaces) {
    PARENT(Object);
HEAD
for ((i = 0; i < K; i++)); do
    printf '    *IMPLEMENT(I%s) = (I%s){ .F%s = AllFn%s };\n' "$i" "$i" "$i" "$i"
done
cat <<'HEAD'
}

VTABLE(OneIface) {
    PARENT(Object);
HEAD
printf '    *IMPLEMENT(I%s) = (I%s){ .F%s = OneFn%s };\n' "$LAST" "$LAST" "$LAST" "$LAST"
cat <<'HEAD'
}

HEAD
cat <<EOF
int main(void) {
    AllIfaces a;
    OneIface  o;
    CONSTRUCT(AllIfaces, &a, 1);
    CONSTRUCT(OneIface,  &o, 2);

    struct timespec s, e;
    const long long N = 300000000LL;
    long long sum = 0;
    double ns;

    printf("interfaces=%d vtable_slots=%zu (incl. IObject)\\n", $K, ((Object*)&a)->cls->nslots);

    printf("  all->mid   I$MID: ");
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &s);
    for (long long i = 0; i < N; i++)
        sum += METHOD(&a, I$MID)->F$MID((Object*)&a);
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &e);
    ns = (e.tv_sec - s.tv_sec) * 1e9 + (e.tv_nsec - s.tv_nsec);
    printf("%.1f ns/call (sum=%lld)\\n", ns / (double)N, sum);

    printf("  all->last  I$LAST: ");
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &s);
    for (long long i = 0; i < N; i++)
        sum += METHOD(&a, I$LAST)->F$LAST((Object*)&a);
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &e);
    ns = (e.tv_sec - s.tv_sec) * 1e9 + (e.tv_nsec - s.tv_nsec);
    printf("%.1f ns/call (sum=%lld)\\n", ns / (double)N, sum);

    printf("  one->last  I$LAST: ");
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &s);
    for (long long i = 0; i < N; i++)
        sum += METHOD(&o, I$LAST)->F$LAST((Object*)&o);
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &e);
    ns = (e.tv_sec - s.tv_sec) * 1e9 + (e.tv_nsec - s.tv_nsec);
    printf("%.1f ns/call (sum=%lld)\\n", ns / (double)N, sum);

    return 0;
}
EOF
}