/*
 * Калькулятор выражений: выражение строится как полиморфное дерево
 * (паттерн Composite) и вычисляется рекурсивно.
 *
 * Демонстрирует:
 *   - один интерфейс IAst, реализованный несколькими несвязанными классами;
 *   - рекурсивные виртуальные вызовы через METHOD на Object*-полях;
 *   - переопределение IObject::ToString и IObject::Equals (value-семантика);
 *   - переопределение IObject::Destructor с вызовом версии предка через
 *     SUPER_METHOD(Object, IObject).
 *
 * Выражение: (2 * (3 + 4)) - 5 = 9
 */
#define OOP_IMPLEMENTATION
#include "oop.h"
#include <stdio.h>

// Интерфейс узла дерева выражений.
INTERFACE(IAst) {
    double (*Eval)(Object* self);
    void   (*Print)(Object* self);
} IAst;

/* ------------------------- LiteralNode: константа ------------------------- */
CLASS(LiteralNode) {
    Object super;
    double value;
} LiteralNode;

static double LiteralEval(Object* self) { return ((LiteralNode*)self)->value; }

static void LiteralPrint(Object* self) { printf("%g", ((LiteralNode*)self)->value); }

// Переопределение IObject::ToString: у литерала есть своё текстовое представление.
static int LiteralToString(Object* self, char* buf, size_t len) {
    return snprintf(buf, len, "Literal(%.3g)", ((LiteralNode*)self)->value);
}

// Переопределение IObject::Equals: value-семантика — два литерала равны, если
// равны их значения (по умолчанию Equals = идентичность адресов).
static int LiteralEquals(Object* self, Object* other) {
    if (self->vTable != other->vTable) return -1; // разные классы
    double a = ((LiteralNode*)self)->value;
    double b = ((LiteralNode*)other)->value;
    return a == b ? 0 : -1;
}

CONSTRUCTOR(LiteralNode)(LiteralNode* self, double v) {
    SUPER(LiteralNode, Object, self);
    self->value = v;
}

VTABLE(LiteralNode) {
    *IMPLEMENT(IAst) = (IAst){ .Eval = LiteralEval, .Print = LiteralPrint };
    IMPLEMENT(IObject)->ToString = LiteralToString;
    IMPLEMENT(IObject)->Equals   = LiteralEquals;
}

/* ------------------- BinaryNode: операция над двумя узлами ------------------- */
CLASS(BinaryNode) {
    Object super;
    Object* left;   // дочерние узлы хранятся полиморфно — как Object*
    Object* right;
    char op;        // '+', '-', '*', '/'
} BinaryNode;

static double BinaryEval(Object* self) {
    BinaryNode* n = (BinaryNode*)self;
    double l = METHOD(n->left,  IAst)->Eval(n->left);  // рекурсивная диспетчеризация
    double r = METHOD(n->right, IAst)->Eval(n->right);
    switch (n->op) {
        case '+': return l + r;
        case '-': return l - r;
        case '*': return l * r;
        case '/': return r != 0.0 ? l / r : 0.0;
    }
    return 0.0;
}

static void BinaryPrint(Object* self) {
    BinaryNode* n = (BinaryNode*)self;
    printf("(");
    METHOD(n->left, IAst)->Print(n->left);
    printf(" %c ", n->op);
    METHOD(n->right, IAst)->Print(n->right);
    printf(")");
}

CONSTRUCTOR(BinaryNode)(BinaryNode* self, char op, Object* left, Object* right) {
    SUPER(BinaryNode, Object, self);
    self->op = op;
    self->left = left;
    self->right = right;
}

// Рекурсивное разрушение поддерева: дозвать до детей, затем — реализация предка.
// (Памятью узлов владеет вызывающий код; здесь демонстрируется цепочка вызовов.)
static void BinaryDestructor(Object* self) {
    BinaryNode* n = (BinaryNode*)self;
    printf("~dtor BinaryNode('%c')\n", n->op);
    if (n->left)  METHOD(n->left,  IObject)->Destructor(n->left);
    if (n->right) METHOD(n->right, IObject)->Destructor(n->right);
    SUPER_METHOD(Object, IObject)->Destructor(self);
}

VTABLE(BinaryNode) {
    *IMPLEMENT(IAst) = (IAst){ .Eval = BinaryEval, .Print = BinaryPrint };
    IMPLEMENT(IObject)->Destructor = BinaryDestructor;
}

int main(void) {
    // Дерево:  (2 * (3 + 4)) - 5
    LiteralNode t2, t3, f4, f5;
    BinaryNode add, mul, whole;

    CONSTRUCT(LiteralNode, &t3, 3.0);
    CONSTRUCT(LiteralNode, &f4, 4.0);
    CONSTRUCT(BinaryNode, &add, '+', (Object*)&t3, (Object*)&f4);

    CONSTRUCT(LiteralNode, &t2, 2.0);
    CONSTRUCT(BinaryNode, &mul, '*', (Object*)&t2, (Object*)&add);

    CONSTRUCT(LiteralNode, &f5, 5.0);
    CONSTRUCT(BinaryNode, &whole, '-', (Object*)&mul, (Object*)&f5);

    printf("выражение: ");
    METHOD(&whole, IAst)->Print((Object*)&whole);
    printf("\n");

    printf("результат: %g\n", METHOD(&whole, IAst)->Eval((Object*)&whole));

    // ToString (переопределён у LiteralNode)
    char buf[64];
    METHOD(&t2, IObject)->ToString((Object*)&t2, buf, sizeof buf);
    printf("ToString(2.0):  %s\n", buf);

    // Equals: value-семантика у литералов ...
    LiteralNode dup;
    CONSTRUCT(LiteralNode, &dup, 2.0);
    printf("Lit(2)==Lit(2): %s\n",
           METHOD(&t2, IObject)->Equals((Object*)&t2, (Object*)&dup) == 0 ? "equal" : "NOT equal");
    // ... против идентичности по умолчанию у BinaryNode
    printf("Bin==Bin (def): %s\n",
           METHOD(&mul, IObject)->Equals((Object*)&mul, (Object*)&whole) == 0 ? "equal" : "NOT equal");

    // Рекурсивный Destructor: покажет цепочку разрушения поддерева
    METHOD(&whole, IObject)->Destructor((Object*)&whole);
    return 0;
}