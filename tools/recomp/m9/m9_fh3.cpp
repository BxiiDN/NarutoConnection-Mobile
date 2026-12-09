// M9: unit yang dikompilasi dengan /d2FH4- -> __CxxFrameHandler3 (format FuncInfo klasik).
#include "m9.h"
struct Obj3 { int id; Obj3(int i) : id(i) { m9_log("Obj3", id); } ~Obj3() { m9_log("~Obj3", id); } };
#include "m9_types.h"
typedef void (*cb_t)(int);
NOINLINE int fh3_catch_from(cb_t f, int v) {
    Obj3 guard(v);
    try { Obj3 in(v + 1); f(v); return -1; }
    catch (const Base &b) { Obj3 c(v + 2); m9_log("fh3 catch Base", b.b); return b.kind(); }
    catch (int i) { m9_log("fh3 catch int", i); return i; }
}
NOINLINE void fh3_throw(int v) { Obj3 a(v); if (m9_vol == 0) throw Der(v); }
NOINLINE int fh3_nested(int v) {
    int r = 0;
    try { Obj3 a(v); throw v; }
    catch (int x) {
        try { Obj3 b(x + 1); throw x + 1; } catch (int y) { m9_log("fh3 inner", y); r = y; }
        m9_log("fh3 after inner", x);
    }
    return r;
}
NOINLINE int fh3_catch_local(int v) {
    try { throw v; } catch (int x) { Obj3 inside(x); if (m9_vol == 0) throw x + 1; }
    return 0;
}
