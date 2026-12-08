/*
 * Событийная шина (паттерн Observer/Publisher-Subscriber).
 *
 * Несвязанные классы AudioSystem, Achievements и GameStats реализуют один
 * интерфейс IObserver и подписываются на события шины EventBus.
 *
 * Демонстрирует:
 *   - интерфейс как «контракт способности»: наблюдатели не имеют общего
 *     предка, кроме всех-классов-наследников Object;
 *   - хранение разнородных подписчиков в массиве Object*;
 *   - динамическую подписку/отписку (bus_attach / bus_detach);
 *   - рассылку события полиморфным вызовом METHOD в цикле.
 */
#define OOP_IMPLEMENTATION
#include "oop.h"
#include <stdio.h>
#include <string.h>

INTERFACE(IObserver) {
    void (*OnEvent)(Object* self, const char* event, int value);
} IObserver;

/* --------------------------- AudioSystem --------------------------- */
CLASS(AudioSystem) { Object super; } AudioSystem;

static void AudioOnEvent(Object* self, const char* event, int value) {
    (void)self;
    if (strcmp(event, "enemy_hit") == 0)
        printf("[audio] BOOM! (dmg %d)\n", value);
    else if (strcmp(event, "score") == 0)
        printf("[audio] fanfare, +%d pts\n", value);
    else
        printf("[audio] (silence on \"%s\")\n", event);
}

CONSTRUCTOR(AudioSystem)(AudioSystem* self) { SUPER(Object, self); }

VTABLE(AudioSystem) {
    PARENT(Object);
    *IMPLEMENT(IObserver) = (IObserver){ .OnEvent = AudioOnEvent };
}

/* --------------------------- Achievements --------------------------- */
CLASS(Achievements) {
    Object super;
    int combo;
} Achievements;

static void AchOnEvent(Object* self, const char* event, int value) {
    Achievements* a = (Achievements*)self;
    (void)value;
    if (strcmp(event, "enemy_hit") == 0) {
        a->combo++;
        printf("[ach] combo x%d\n", a->combo);
        if (a->combo == 3) printf("[ach] *** ACHIEVEMENT UNLOCKED: killing spree! ***\n");
    } else if (strcmp(event, "reset") == 0) {
        a->combo = 0;
        printf("[ach] combo reset\n");
    }
}

CONSTRUCTOR(Achievements)(Achievements* self) {
    SUPER(Object, self);
    self->combo = 0;
}

VTABLE(Achievements) {
    PARENT(Object);
    *IMPLEMENT(IObserver) = (IObserver){ .OnEvent = AchOnEvent };
}

/* ----------------------------- GameStats ----------------------------- */
CLASS(GameStats) {
    Object super;
    int hits;
    int score;
} GameStats;

static void StatsOnEvent(Object* self, const char* event, int value) {
    GameStats* s = (GameStats*)self;
    if (strcmp(event, "enemy_hit") == 0) s->hits++;
    else if (strcmp(event, "score") == 0) s->score += value;
    else if (strcmp(event, "game_over") == 0)
        printf("[stats] totals: hits=%d, score=%d\n", s->hits, s->score);
}

CONSTRUCTOR(GameStats)(GameStats* self) {
    SUPER(Object, self);
    self->hits = 0;
    self->score = 0;
}

VTABLE(GameStats) {
    PARENT(Object);
    *IMPLEMENT(IObserver) = (IObserver){ .OnEvent = StatsOnEvent };
}

/* ------------------------- EventBus (обычный класс) ------------------------- */
#define MAX_SUBSCRIBERS 8

CLASS(EventBus) {
    Object super;
    Object* subs[MAX_SUBSCRIBERS];
    int n;
} EventBus;

static void bus_attach(EventBus* b, Object* obs) {
    if (b->n < MAX_SUBSCRIBERS) b->subs[b->n++] = obs;
}

static void bus_detach(EventBus* b, Object* obs) {
    for (int i = 0; i < b->n; i++) {
        if (b->subs[i] == obs) {
            for (int j = i; j < b->n - 1; j++) b->subs[j] = b->subs[j + 1];
            b->n--;
            return;
        }
    }
}

static void bus_emit(EventBus* b, const char* event, int value) {
    for (int i = 0; i < b->n; i++)
        METHOD(b->subs[i], IObserver)->OnEvent(b->subs[i], event, value);
}

CONSTRUCTOR(EventBus)(EventBus* self) {
    SUPER(Object, self);
    self->n = 0;
}

VTABLE(EventBus) {
    PARENT(Object);
    (void)oop_cls;   // без интерфейсов; подписчики рассылаются через IObserver
}

int main(void) {
    AudioSystem  audio;
    Achievements ach;
    GameStats    stats;

    CONSTRUCT(AudioSystem, &audio);
    CONSTRUCT(Achievements, &ach);
    CONSTRUCT(GameStats, &stats);

    EventBus bus;
    CONSTRUCT(EventBus, &bus);
    bus_attach(&bus, (Object*)&audio);
    bus_attach(&bus, (Object*)&ach);
    bus_attach(&bus, (Object*)&stats);

    printf("== battle ==\n");
    bus_emit(&bus, "enemy_hit", 10);
    bus_emit(&bus, "enemy_hit", 8);
    bus_emit(&bus, "enemy_hit", 12);

    printf("\n== sound muted ==\n");
    bus_detach(&bus, (Object*)&audio);          // звук уходит, ачивка/статистика остаются
    bus_emit(&bus, "enemy_hit", 20);

    printf("\n== score + game over ==\n");
    bus_emit(&bus, "score", 100);
    bus_emit(&bus, "game_over", 0);
    return 0;
}