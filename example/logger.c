/*
 * Логгер с декораторами (composition / delegation).
 *
 * IWriter — интерфейс «умею записать строку куда-то». ConsoleWriter пишет
 * в stdout, FileWriter — в файл (и закрывает его в деструкторе), а
 * декораторы UpperWriter и PrefixWriter оборачивают другой IWriter и
 * делегируют ему обработанный текст.
 *
 * Демонстрирует:
 *   - композицию вместо наследования: цепочка
 *         Logger -> PrefixWriter -> UpperWriter -> ConsoleWriter/FileWriter;
 *   - один интерфейс IWriter у несвязанных классов (терминалы и декораторы);
 *   - переопределение IObject::Destructor для освобождения ресурса (FILE*);
 *   - обычные методы класса (не интерфейсные) с вариативными аргументами.
 */
#define OOP_IMPLEMENTATION
#include "oop.h"
#include <stdio.h>
#include <ctype.h>
#include <stdarg.h>

INTERFACE(IWriter) {
    void (*Write)(Object* self, const char* line);
} IWriter;

/* ------------------------- ConsoleWriter (stdout) ------------------------- */
CLASS(ConsoleWriter) {
    Object super;
    const char* label;
} ConsoleWriter;

static void ConsoleWrite(Object* self, const char* line) {
    printf("[%s] %s\n", ((ConsoleWriter*)self)->label, line);
}

static void ConsoleDestructor(Object* self) {
    printf("(console writer closed)\n");
    SUPER_METHOD(Object, IObject)->Destructor(self);
}

CONSTRUCTOR(ConsoleWriter)(ConsoleWriter* self, const char* label) {
    SUPER(Object, self);
    self->label = label;
}

VTABLE(ConsoleWriter) {
    PARENT(Object);
    *IMPLEMENT(IWriter) = (IWriter){ .Write = ConsoleWrite };
    IMPLEMENT(IObject)->Destructor = ConsoleDestructor;
}

/* --------------------------- FileWriter (файл) --------------------------- */
CLASS(FileWriter) {
    Object super;
    FILE* f;
} FileWriter;

static void FileWrite(Object* self, const char* line) {
    fprintf(((FileWriter*)self)->f, "%s\n", line);
}

// Деструктор закрывает дескриптор — освобождение ресурса через виртуальный
// метод (вызывается и напрямую, и по цепочке).
static void FileDestructor(Object* self) {
    FileWriter* w = (FileWriter*)self;
    if (w->f) fclose(w->f);
    SUPER_METHOD(Object, IObject)->Destructor(self);
}

CONSTRUCTOR(FileWriter)(FileWriter* self, const char* path) {
    SUPER(Object, self);
    self->f = fopen(path, "w");
}

VTABLE(FileWriter) {
    PARENT(Object);
    *IMPLEMENT(IWriter) = (IWriter){ .Write = FileWrite };
    IMPLEMENT(IObject)->Destructor = FileDestructor;
}

/* --------------- Декоратор: переводит текст в верхний регистр --------------- */
CLASS(UpperWriter) {
    Object super;
    Object* inner;   // обёрнутый IWriter
} UpperWriter;

static void UpperWrite(Object* self, const char* line) {
    UpperWriter* u = (UpperWriter*)self;
    char buf[256];
    size_t i = 0;
    while (line[i] && i < sizeof(buf) - 1) {
        buf[i] = (char)toupper((unsigned char)line[i]);
        i++;
    }
    buf[i] = '\0';
    METHOD(u->inner, IWriter)->Write(u->inner, buf);   // делегирование
}

CONSTRUCTOR(UpperWriter)(UpperWriter* self, Object* inner) {
    SUPER(Object, self);
    self->inner = inner;
}

VTABLE(UpperWriter) {
    PARENT(Object);
    *IMPLEMENT(IWriter) = (IWriter){ .Write = UpperWrite };
    // Destructor не переопределён: ресурсов у декоратора нет.
}

/* -------------------------- Декоратор: префикс -------------------------- */
CLASS(PrefixWriter) {
    Object super;
    Object* inner;
    const char* prefix;
} PrefixWriter;

static void PrefixWrite(Object* self, const char* line) {
    PrefixWriter* p = (PrefixWriter*)self;
    char buf[256];
    snprintf(buf, sizeof buf, "%s%s", p->prefix, line);
    METHOD(p->inner, IWriter)->Write(p->inner, buf);
}

CONSTRUCTOR(PrefixWriter)(PrefixWriter* self, const char* prefix, Object* inner) {
    SUPER(Object, self);
    self->prefix = prefix;
    self->inner = inner;
}

VTABLE(PrefixWriter) {
    PARENT(Object);
    *IMPLEMENT(IWriter) = (IWriter){ .Write = PrefixWrite };
}

/* ---------------------- Logger: клиент интерфейса IWriter ---------------------- */
typedef enum { LVL_INFO, LVL_WARN, LVL_ERR } LogLevel;

CLASS(Logger) {
    Object super;
    Object* writer;   // куда пишем (терминал или цепочка декораторов)
} Logger;

// Обычный (не интерфейсный) метод класса: собирает строку и шлёт в writer.
static void LogMessage(Logger* l, LogLevel level, const char* fmt, ...) {
    char line[256];
    const char* tag = level == LVL_ERR ? "ERR" : level == LVL_WARN ? "WARN" : "INFO";
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    char full[300];
    snprintf(full, sizeof full, "[%s] %s", tag, line);
    if (l->writer) METHOD(l->writer, IWriter)->Write(l->writer, full);
}

CONSTRUCTOR(Logger)(Logger* self, Object* writer) {
    SUPER(Object, self);
    self->writer = writer;
}

VTABLE(Logger) {
    PARENT(Object);
    (void)oop_cls;   // интерфейсов нет — только обычные методы
}

int main(void) {
    ConsoleWriter console;
    FileWriter    file;

    CONSTRUCT(ConsoleWriter, &console, "stdout");
    CONSTRUCT(FileWriter,    &file,    "/tmp/oop_logger.log");

    // Цепочка декораторов: console <- upper <- prefix
    UpperWriter upper;
    CONSTRUCT(UpperWriter, &upper, (Object*)&console);

    PrefixWriter pref;
    CONSTRUCT(PrefixWriter, &pref, "app: ", (Object*)&upper);

    Logger log;
    CONSTRUCT(Logger, &log, (Object*)&pref);
    LogMessage(&log, LVL_INFO, "startup complete (v%d, mem %.1f%%)", 1, 42.5);
    LogMessage(&log, LVL_WARN, "disk at %d%% capacity", 87);

    // Второй логгер — сразу в файл, без декораторов
    Logger filelog;
    CONSTRUCT(Logger, &filelog, (Object*)&file);
    LogMessage(&filelog, LVL_INFO, "audit trail started");
    LogMessage(&filelog, LVL_ERR, "something failed: %s", "out of memory");

    // Деструктор FileWriter закрывает файловый дескриптор.
    METHOD(&file, IObject)->Destructor((Object*)&file);
    METHOD(&console, IObject)->Destructor((Object*)&console);
    printf("file -> /tmp/oop_logger.log\n");
    return 0;
}