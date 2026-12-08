/* liboop.so: run-time for the oop.h scheme, built the "usual dll" way.
 *
 * This is the SINGLE translation unit with OOP_IMPLEMENTATION in the whole
 * program: it owns the interface registry (oop_iface_register) and the base
 * Object type (constructor, IObject vtable). Everything else — class
 * libraries such as libshape.so and executables — links against this dll and
 * shares its registry, so the same interface name yields the same id on all
 * sides of every .so/exe boundary.
 *
 * A user who wants a self-contained binary instead can compile OOP_IMPLEMENTATION
 * into one TU of their executable; the header does not care which side hosts
 * the runtime, only that there is exactly one host per program.
 */
#define OOP_IMPLEMENTATION
#include "oop.h"