/*
 * Конечный автомат (FSM): Idle -> Playing -> Paused -> Playing -> ... -> GameOver.
 *
 * Демонстрирует:
 *   - состояние — это объект за Object*, реализующий интерфейс IState
 *     (Enter / Update / Exit);
 *   - полиморфную замену активного состояния в рантайме (машина держит
 *     Object* current и переключает его через реестр состояний);
 *   - цикл обновлений: Update возвращает имя следующего состояния либо NULL
 *     (машина останавливается);
 *   - переопределение IObject::ToString у PlayingState.
 */
#define OOP_IMPLEMENTATION
#include "oop.h"
#include <stdio.h>
#include <string.h>

INTERFACE(IState) {
    void        (*Enter)(Object* self);
    const char* (*Update)(Object* self);   // имя следующего состояния;
                                           // имя текущего — продолжить тикать в нём;
                                           // NULL — остановить машину
    void        (*Exit)(Object* self);
} IState;

/* ------------------------------ IdleState ------------------------------ */
CLASS(IdleState) { Object super; } IdleState;

static void IdleEnter(Object* self) { (void)self; puts("> state: Idle"); }
static const char* IdleUpdate(Object* self) {
    (void)self;
    puts("  Idle: time to play!");
    return "Playing";
}
static void IdleExit(Object* self) { (void)self; }

CONSTRUCTOR(IdleState)(IdleState* self) { SUPER(Object, self); }

VTABLE(IdleState) {
    PARENT(Object);
    *IMPLEMENT(IState) = (IState){ .Enter = IdleEnter, .Update = IdleUpdate, .Exit = IdleExit };
}

/* ---------------------------- PlayingState ---------------------------- */
CLASS(PlayingState) {
    Object super;
    int ticks;
    int score;
} PlayingState;

static void PlayingEnter(Object* self) {
    printf("> state: Playing (score=%d)\n", ((PlayingState*)self)->score);
}

static const char* PlayingUpdate(Object* self) {
    PlayingState* p = (PlayingState*)self;
    p->score += 5;
    p->ticks++;
    printf("  Playing: +5 pts -> score=%d (tick %d)\n", p->score, p->ticks);
    if (p->score >= 30) return "GameOver";
    if (p->ticks % 3 == 0) return "Paused";   // пауза каждые 3 тика
    return "Playing";                          // остаёмся: машина тикает дальше
}

static void PlayingExit(Object* self) { (void)self; }

// Переопределение IObject::ToString — своя печать состояния.
static int PlayingToString(Object* self, char* buf, size_t len) {
    PlayingState* p = (PlayingState*)self;
    return snprintf(buf, len, "PlayingState(ticks=%d, score=%d)", p->ticks, p->score);
}

CONSTRUCTOR(PlayingState)(PlayingState* self) {
    SUPER(Object, self);
    self->ticks = 0;
    self->score = 0;
}

VTABLE(PlayingState) {
    PARENT(Object);
    *IMPLEMENT(IState) = (IState){ .Enter = PlayingEnter, .Update = PlayingUpdate, .Exit = PlayingExit };
    IMPLEMENT(IObject)->ToString = PlayingToString;
}

/* ------------------------------ PausedState ------------------------------ */
CLASS(PausedState) { Object super; } PausedState;

static void PausedEnter(Object* self) { (void)self; puts("> state: Paused"); }
static const char* PausedUpdate(Object* self) {
    (void)self;
    puts("  Paused: resuming");
    return "Playing";   // циклический переход Playing <-> Paused
}
static void PausedExit(Object* self) { (void)self; }

CONSTRUCTOR(PausedState)(PausedState* self) { SUPER(Object, self); }

VTABLE(PausedState) {
    PARENT(Object);
    *IMPLEMENT(IState) = (IState){ .Enter = PausedEnter, .Update = PausedUpdate, .Exit = PausedExit };
}

/* ----------------------------- GameOverState ----------------------------- */
CLASS(GameOverState) { Object super; } GameOverState;

static void GameOverEnter(Object* self) { (void)self; puts("> state: GameOver"); }
static const char* GameOverUpdate(Object* self) { (void)self; return NULL; }   // стоп
static void GameOverExit(Object* self) { (void)self; }

CONSTRUCTOR(GameOverState)(GameOverState* self) { SUPER(Object, self); }

VTABLE(GameOverState) {
    PARENT(Object);
    *IMPLEMENT(IState) = (IState){ .Enter = GameOverEnter, .Update = GameOverUpdate, .Exit = GameOverExit };
}

/* --------------------------- StateMachine (обычный класс) --------------------------- */
CLASS(StateMachine) {
    Object super;
    const char* names[4];   // реестр состояний по именам
    Object*     states[4];
    int n;
    Object* current;
    const char* curName;    // имя активного состояния
} StateMachine;

static void sm_register(StateMachine* m, const char* name, Object* st) {
    m->names[m->n] = name;
    m->states[m->n] = st;
    m->n++;
}

static Object* sm_find(StateMachine* m, const char* name) {
    for (int i = 0; i < m->n; i++)
        if (strcmp(m->names[i], name) == 0) return m->states[i];
    return NULL;
}

// Переход: Exit из старого состояния, Enter в новое.
static void sm_goto(StateMachine* m, const char* name) {
    if (m->current) METHOD(m->current, IState)->Exit(m->current);
    m->current = sm_find(m, name);
    m->curName = name;
    if (m->current) METHOD(m->current, IState)->Enter(m->current);
}

// Цикл тиков: Update возвращает имя для перехода; то же имя — остаёмся в
// состоянии (callback позовётся снова); NULL — машина останавливается.
static void sm_run(StateMachine* m) {
    if (!m->current) return;
    for (;;) {
        const char* next = METHOD(m->current, IState)->Update(m->current);
        if (next == NULL) break;
        if (strcmp(next, m->curName) != 0) sm_goto(m, next);
    }
}

CONSTRUCTOR(StateMachine)(StateMachine* self) {
    SUPER(Object, self);
    self->n = 0;
    self->current = NULL;
    self->curName = NULL;
}

VTABLE(StateMachine) {
    PARENT(Object);
    (void)oop_cls;   // машина — обычный класс без интерфейсов
}

int main(void) {
    IdleState    idle;
    PlayingState playing;
    PausedState  paused;
    GameOverState over;

    CONSTRUCT(IdleState, &idle);
    CONSTRUCT(PlayingState, &playing);
    CONSTRUCT(PausedState, &paused);
    CONSTRUCT(GameOverState, &over);

    StateMachine m;
    CONSTRUCT(StateMachine, &m);
    sm_register(&m, "Idle",     (Object*)&idle);
    sm_register(&m, "Playing",  (Object*)&playing);
    sm_register(&m, "Paused",   (Object*)&paused);
    sm_register(&m, "GameOver", (Object*)&over);

    sm_goto(&m, "Idle");   // старт
    sm_run(&m);

    char b[64];
    METHOD(&playing, IObject)->ToString((Object*)&playing, b, sizeof b);
    printf("\nfinal: %s\n", b);
    return 0;
}