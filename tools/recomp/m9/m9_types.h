// M9: tipe dengan konstruktor/destruktor tercatat, dipakai unit FH4 dan FH3.
#pragma once
#include "m9.h"
// ---------- tipe yang dilacak ----------
struct Obj {
    int id;
    Obj(int i) : id(i) { m9_log("Obj", id); }
    Obj(const Obj &o) : id(o.id + 100) { m9_log("Obj(copy)", id); }
    ~Obj() { m9_log("~Obj", id); }
};
struct Base {
    int b;
    Base(int x) : b(x) { m9_log("Base", b); }
    Base(const Base &o) : b(o.b + 1000) { m9_log("Base(copy)", b); }
    virtual ~Base() { m9_log("~Base", b); }
    virtual int kind() const { return 1; }
};
struct Mid : Base { Mid(int x) : Base(x) {} Mid(const Mid &o) : Base(o) { m9_log("Mid(copy)", b); } ~Mid() { m9_log("~Mid", b); } int kind() const override { return 2; } };
struct Der : Mid { Der(int x) : Mid(x) {} Der(const Der &o) : Mid(o) { m9_log("Der(copy)", b); } ~Der() { m9_log("~Der", b); } int kind() const override { return 3; } };
struct VB { int v = 5; virtual ~VB() {} };                     // pewarisan virtual: CT_HasVirtualBase
struct VL : virtual VB { int l = 6; };
struct VR : virtual VB { int r = 7; };
struct VD : VL, VR { int d = 8; VD() { m9_log("VD", d); } VD(const VD &o) : VB(o), VL(o), VR(o) { d = o.d + 1; m9_log("VD(copy)", d); } ~VD() { m9_log("~VD", d); } };

