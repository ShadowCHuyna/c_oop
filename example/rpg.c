/*
 * Мини-боевая симуляция (свободный бой на арене).
 *
 * Демонстрирует:
 *   - иерархию Creature -> Player / Goblin: Goblin НЕ переопределяет
 *     ICombatant и берёт реализацию предка (двухфазная инициализация
 *     vtable переносит интерфейсы базового класса на производный);
 *   - переопределение метода интерфейса в наследнике с вызовом версии
 *     предка через SUPER_METHOD(Creature, ICombatant): броня игрока
 *     поглощает часть урона, остальное уходит в базовую реализацию;
 *   - разнородные объекты (Player, Goblin, Statue) в одном массиве Object*:
 *     интерфейс ICombatant как «способность», а не «тип»;
 *   - нефатальную проверку GET_VTABLE: не всякий труп умеет давать лут.
 */
#define OOP_IMPLEMENTATION
#include "oop.h"
#include <stdio.h>

// Интерфейс «умеет драться».
INTERFACE(ICombatant) {
    double (*Attack)(Object* self);          // урон за ход
    void   (*TakeHit)(Object* self, double dmg);
    bool   (*IsAlive)(Object* self);
} ICombatant;

// Интерфейс «с него можно снять лут».
INTERFACE(ILootable) {
    const char* (*Loot)(Object* self);
} ILootable;

/* --------------------------- Базовое существо --------------------------- */
CLASS(Creature) {
    Object super;
    const char* name;
    double hp;
    double atk;
} Creature;

static double CreatureAttack(Object* self) { return ((Creature*)self)->atk; }

static void CreatureTakeHit(Object* self, double dmg) {
    Creature* c = (Creature*)self;
    c->hp -= dmg;
    if (c->hp < 0) c->hp = 0;
    printf("%s получает %.0f урона -> HP %.0f\n", c->name, dmg, c->hp);
}

static bool CreatureIsAlive(Object* self) { return ((Creature*)self)->hp > 0; }

// Наследуется и Player, и Goblin (для последнего — через vtable предка).
static int CreatureToString(Object* self, char* buf, size_t len) {
    Creature* c = (Creature*)self;
    return snprintf(buf, len, "%s (hp=%.0f, atk=%.0f)", c->name, c->hp, c->atk);
}

CONSTRUCTOR(Creature)(Creature* self, const char* name, double hp, double atk) {
    SUPER(Object, self);
    self->name = name;
    self->hp = hp;
    self->atk = atk;
}

VTABLE(Creature) {
    PARENT(Object);
    *IMPLEMENT(ICombatant) = (ICombatant){
        .Attack  = CreatureAttack,
        .TakeHit = CreatureTakeHit,
        .IsAlive = CreatureIsAlive,
    };
    IMPLEMENT(IObject)->ToString = CreatureToString;
}

/* -------------------- Player: броня + SUPER_METHOD -------------------- */
CLASS(Player) {
    Creature super;   // extends Creature (встраиваем структуру предка)
    double armor;     // поглощает до armor единиц урона за удар
} Player;

static double PlayerAttack(Object* self) {
    return CreatureAttack((Object*)self);   // урон как у предка; Player IS-A Creature
}

static void PlayerTakeHit(Object* self, double dmg) {
    Player* p = (Player*)self;
    double absorbed = p->armor < dmg ? p->armor : dmg;
    printf("броня поглощает %.0f урона\n", absorbed);
    // остаток урона обрабатывает базовая реализация Creature
    SUPER_METHOD(Creature, ICombatant)->TakeHit(self, dmg - absorbed);
}

CONSTRUCTOR(Player)(Player* self, const char* name, double hp, double atk, double armor) {
    SUPER(Creature, self, name, hp, atk);
    self->armor = armor;
}

VTABLE(Player) {
    PARENT(Creature);
    *IMPLEMENT(ICombatant) = (ICombatant){
        .Attack  = PlayerAttack,
        .TakeHit = PlayerTakeHit,
        .IsAlive = CreatureIsAlive,   // переиспользуем готовую функцию предка
    };
}

/* --------------------- Goblin: наследует ICombatant --------------------- */
CLASS(Goblin) {
    Creature super;   // extends Creature
    int teeth;
} Goblin;

static const char* GoblinLoot(Object* self) {
    static char loot[64];
    snprintf(loot, sizeof loot, "клык гоблина x%d", ((Goblin*)self)->teeth);
    return loot;
}

CONSTRUCTOR(Goblin)(Goblin* self, const char* name, double hp, double atk) {
    SUPER(Creature, self, name, hp, atk);
    self->teeth = 3;
}

VTABLE(Goblin) {
    PARENT(Creature);
    // ICombatant здесь НЕ регистрируем: реализация приходит от Creature
    // (двухфазный SETUP_VTABLE копирует интерфейсы предка на vtable Goblin).
    *IMPLEMENT(ILootable) = (ILootable){ .Loot = GoblinLoot };
}

/* ------------------- Statue: не Creature, но тоже ICombatant ------------------- */
CLASS(Statue) {
    Object super;
    double hp;
    double atk;
} Statue;

static double StatueAttack(Object* self) { return ((Statue*)self)->atk; }

static void StatueTakeHit(Object* self, double dmg) {
    Statue* s = (Statue*)self;
    s->hp -= dmg;
    if (s->hp < 0) s->hp = 0;
    printf("статуя получает %.0f урона -> HP %.0f\n", dmg, s->hp);
}

static bool StatueIsAlive(Object* self) { return ((Statue*)self)->hp > 0; }

CONSTRUCTOR(Statue)(Statue* self, double hp, double atk) {
    SUPER(Object, self);
    self->hp = hp;
    self->atk = atk;
}

VTABLE(Statue) {
    PARENT(Object);
    *IMPLEMENT(ICombatant) = (ICombatant){
        .Attack  = StatueAttack,
        .TakeHit = StatueTakeHit,
        .IsAlive = StatueIsAlive,
    };
}

/* ------------------------------ Бой на арене ------------------------------ */

static int NextAlive(Object** ring, int n, int from) {
    for (int i = 1; i <= n; i++) {
        int idx = (from + i) % n;
        if (METHOD(ring[idx], ICombatant)->IsAlive(ring[idx])) return idx;
    }
    return -1;
}

static int AliveCount(Object** ring, int n) {
    int k = 0;
    for (int i = 0; i < n; i++)
        if (METHOD(ring[i], ICombatant)->IsAlive(ring[i])) k++;
    return k;
}

int main(void) {
    Player player;
    Goblin goblin;
    Statue statue;

    CONSTRUCT(Player, &player, "герой",   20, 10, 3);   // hp, atk, armor
    CONSTRUCT(Goblin, &goblin, "гоблин",  30,  8);
    CONSTRUCT(Statue, &statue,            40,  3);

    // Разнородные бойцы в одном массиве Object*.
    Object* ring[3] = { (Object*)&player, (Object*)&goblin, (Object*)&statue };
    const int n = 3;

    for (int round = 1; AliveCount(ring, n) > 1 && round <= 20; round++) {
        printf("== раунд %d ==\n", round);
        for (int i = 0; i < n; i++) {
            if (!METHOD(ring[i], ICombatant)->IsAlive(ring[i])) continue;
            int tgt = NextAlive(ring, n, i);
            if (tgt < 0) break;
            double dmg = METHOD(ring[i], ICombatant)->Attack(ring[i]);
            METHOD(ring[tgt], ICombatant)->TakeHit(ring[tgt], dmg);
        }
    }

    // Лут: нефатальная проверка — есть ли ILootable у разгромленного гоблина?
    const char* loot = NULL;
    if (!METHOD(&goblin, ICombatant)->IsAlive((Object*)&goblin) &&
        GET_VTABLE(&goblin, ILootable))
        loot = METHOD(&goblin, ILootable)->Loot((Object*)&goblin);
    if (loot)
        printf("\nС трупа гоблина снят лут: %s\n", loot);
    else
        printf("\nЛута нет\n");

    // ToString унаследован от Creature: Player его не переопределял.
    char b[64];
    METHOD(&player, IObject)->ToString((Object*)&player, b, sizeof b);
    printf("Итог. %s\n", b);
    return 0;
}