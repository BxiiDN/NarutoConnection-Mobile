// M7: uji sistem file Win32 sintetis milik proyek (bukan kode game). Data uji dibuat harness secara deterministik.
typedef unsigned long long u64; typedef unsigned int u32; typedef long long i64; typedef unsigned char u8;
#define W extern "C" __declspec(dllimport)
#define EXPORT extern "C" __declspec(dllexport)
#define INV ((void *)~0ull)
#define GR 0x80000000u
#define GW 0x40000000u
struct OV { u64 internal, internalHigh; u32 off, offHigh; void *ev; };
struct FD { u32 attr; u32 ct[2], at[2], mt[2]; u32 szHi, szLo, r0, r1; wchar_t name[260]; wchar_t alt[14]; };
W void *CreateFileW(const wchar_t *, u32, u32, void *, u32, u32, void *);
W void *CreateFileA(const char *, u32, u32, void *, u32, u32, void *);
W int ReadFile(void *, void *, u32, u32 *, OV *);
W int WriteFile(void *, const void *, u32, u32 *, OV *);
W int SetFilePointerEx(void *, i64, i64 *, u32);
W u32 SetFilePointer(void *, long, long *, u32);
W int GetFileSizeEx(void *, i64 *);
W u32 GetFileSize(void *, u32 *);
W u32 GetFileType(void *);
W int FlushFileBuffers(void *);
W int SetEndOfFile(void *);
W int GetFileInformationByHandleEx(void *, int, void *, u32);
W u32 GetFileAttributesW(const wchar_t *);
W int CreateDirectoryW(const wchar_t *, void *);
W int DeleteFileW(const wchar_t *);
W int MoveFileW(const wchar_t *, const wchar_t *);
W int CopyFileW(const wchar_t *, const wchar_t *, int);
W int RemoveDirectoryW(const wchar_t *);
static_assert(sizeof(FD) == 592, "WIN32_FIND_DATAW");
W void *FindFirstFileW(const wchar_t *, FD *);
W int FindNextFileW(void *, FD *);
W int FindClose(void *);
W u32 GetLastError();
W void SetLastError(u32);
W int CloseHandle(void *);
W void *CreateEventW(void *, int, int, const wchar_t *);
W u32 WaitForSingleObject(void *, u32);
W u32 WaitForMultipleObjects(u32, void *const *, int, u32);
W void *CreateThread(void *, u64, u32 (*)(void *), void *, u32, u32 *);
W u32 GetCurrentDirectoryW(u32, wchar_t *);

static u64 mix(u64 h, u64 v) { return (h ^ v) * 0x100000001B3ull; }
static u64 hashbuf(u64 h, const u8 *b, u32 n) { for (u32 i = 0; i < n; i++) h = mix(h, b[i]); return h; }
static u8 g_buf[65536];

// 1. baca berurutan dengan nama berbeda huruf besar/kecil (file aslinya data/test.bin)
EXPORT u64 t_read(u64, u64) {
    void *h = CreateFileW(L"C:\\NSUNSC\\DATA\\Test.BIN", GR, 1, 0, 3, 0x80, 0); if (h == INV) return GetLastError() + 1000000;
    i64 sz = 0; GetFileSizeEx(h, &sz); u64 hh = 0xcbf29ce484222325ull; u32 got, tot = 0;
    while (ReadFile(h, g_buf, 7777, &got, 0) && got) { hh = hashbuf(hh, g_buf, got); tot += got; }
    u32 type = GetFileType(h); CloseHandle(h);
    return mix(mix(hh, (u64)sz), tot) ^ type;
}
// 2. seek: SetFilePointerEx (BEGIN/CURRENT/END) dan SetFilePointer
EXPORT u64 t_seek(u64, u64) {
    void *h = CreateFileA("data\\test.bin", GR, 1, 0, 3, 0, 0); if (h == INV) return 1;
    u64 r = 0; i64 np; u32 got; u8 b[4];
    SetFilePointerEx(h, 50000, &np, 0); ReadFile(h, b, 4, &got, 0); r = mix(r, (u64)np); r = hashbuf(r, b, 4);
    SetFilePointerEx(h, -100, &np, 1); ReadFile(h, b, 4, &got, 0); r = mix(r, (u64)np); r = hashbuf(r, b, 4);
    SetFilePointerEx(h, -3, &np, 2); ReadFile(h, b, 4, &got, 0); r = mix(r, (u64)np); r = mix(r, got); r = hashbuf(r, b, got);
    u32 lo = SetFilePointer(h, 12345, 0, 0); ReadFile(h, b, 4, &got, 0); r = mix(r, lo); r = hashbuf(r, b, 4);
    ReadFile(h, b, 4, &got, 0); u32 eofgot = 99; SetFilePointerEx(h, 0, 0, 2); ReadFile(h, b, 4, &eofgot, 0);   // EOF sinkron: sukses, 0 byte
    r = mix(r, eofgot);
    CloseHandle(h); return r;
}
// 3. OVERLAPPED: offset dari struktur, hasil di Internal/InternalHigh, event diberi sinyal, EOF = gagal ERROR_HANDLE_EOF
EXPORT u64 t_overlapped(u64, u64) {
    void *h = CreateFileW(L"data/test.bin", GR, 1, 0, 3, 0, 0); if (h == INV) return 1;
    OV o = {}; o.off = 90000; o.ev = CreateEventW(0, 1, 0, 0); u32 got = 0;
    int ok = ReadFile(h, g_buf, 20000, &got, &o);
    u32 w = WaitForSingleObject(o.ev, 0);
    u64 r = hashbuf(mix(mix(mix(ok, got), o.internalHigh), w), g_buf, got);
    OV e = {}; e.off = 100000; got = 5; int ok2 = ReadFile(h, g_buf, 10, &got, &e); u32 err = GetLastError();
    CloseHandle(o.ev); CloseHandle(h);
    return mix(mix(mix(r, ok2), err), got);
}
// 4. akar game hanya baca; path di luar ruang nama; file tidak ada
EXPORT u64 t_denied(u64, u64) {
    u64 r = 0;
    void *h = CreateFileW(L"C:\\NSUNSC\\data\\test.bin", GW, 0, 0, 3, 0, 0); r = mix(r, h == INV); r = mix(r, GetLastError());
    h = CreateFileW(L"C:\\NSUNSC\\new.txt", GW, 0, 0, 2, 0, 0); r = mix(r, h == INV); r = mix(r, GetLastError());
    h = CreateFileW(L"D:\\Windows\\win.ini", GR, 0, 0, 3, 0, 0); r = mix(r, h == INV); r = mix(r, GetLastError());
    h = CreateFileW(L"C:\\NSUNSC\\data\\nope.bin", GR, 0, 0, 3, 0, 0); r = mix(r, h == INV); r = mix(r, GetLastError());
    h = CreateFileW(L"C:\\NSUNSC\\nodir\\x.bin", GR, 0, 0, 3, 0, 0); r = mix(r, h == INV); r = mix(r, GetLastError());
    r = mix(r, DeleteFileW(L"C:\\NSUNSC\\data\\test.bin")); r = mix(r, GetLastError());
    return r;
}
// 5. folder save: buat, tulis, baca ulang, CREATE_NEW pada file ada, OPEN_ALWAYS, pindah, salin, hapus, direktori
EXPORT u64 t_save(u64, u64) {
    u64 r = 0; u32 n;
    r = mix(r, CreateDirectoryW(L"C:\\NSCSAVE\\slots", 0));
    r = mix(r, CreateDirectoryW(L"C:\\NSCSAVE\\slots", 0)); r = mix(r, GetLastError());
    void *h = CreateFileW(L"C:\\NSCSAVE\\slots\\slot0.sav", GR | GW, 0, 0, 2, 0x80, 0); r = mix(r, GetLastError());
    for (u32 i = 0; i < 3000; i++) g_buf[i] = (u8)(i * 13 + 1);
    WriteFile(h, g_buf, 3000, &n, 0); r = mix(r, n);
    SetFilePointerEx(h, 1000, 0, 0); SetEndOfFile(h); FlushFileBuffers(h);
    struct { i64 alloc, eof; u32 links; u8 del, dir; } si = {}; GetFileInformationByHandleEx(h, 1, &si, sizeof si); r = mix(mix(r, (u64)si.eof), si.dir);
    CloseHandle(h);
    h = CreateFileW(L"c:\\nscsave\\SLOTS\\SLOT0.SAV", GR, 0, 0, 3, 0, 0); u32 hi = 7; u32 lo = GetFileSize(h, &hi); r = mix(mix(r, lo), hi);
    ReadFile(h, g_buf + 4000, 2000, &n, 0); r = mix(r, n); r = hashbuf(r, g_buf + 4000, n); CloseHandle(h);
    h = CreateFileW(L"C:\\NSCSAVE\\slots\\slot0.sav", GW, 0, 0, 1, 0, 0); r = mix(r, h == INV); r = mix(r, GetLastError());
    h = CreateFileW(L"C:\\NSCSAVE\\slots\\slot0.sav", GW, 0, 0, 4, 0, 0); r = mix(r, GetLastError()); CloseHandle(h);
    r = mix(r, CopyFileW(L"C:\\NSUNSC\\data\\a.cpk", L"C:\\NSCSAVE\\copy.cpk", 1));
    r = mix(r, CopyFileW(L"C:\\NSUNSC\\data\\a.cpk", L"C:\\NSCSAVE\\copy.cpk", 1)); r = mix(r, GetLastError());
    r = mix(r, MoveFileW(L"C:\\NSCSAVE\\slots\\slot0.sav", L"C:\\NSCSAVE\\slots\\slot1.sav"));
    r = mix(r, GetFileAttributesW(L"C:\\NSCSAVE\\slots\\slot0.sav")); r = mix(r, GetLastError());
    r = mix(r, GetFileAttributesW(L"C:\\NSCSAVE\\slots\\slot1.sav"));
    r = mix(r, RemoveDirectoryW(L"C:\\NSCSAVE\\slots")); r = mix(r, GetLastError());
    r = mix(r, DeleteFileW(L"C:\\NSCSAVE\\slots\\slot1.sav")); r = mix(r, DeleteFileW(L"C:\\NSCSAVE\\copy.cpk"));
    r = mix(r, RemoveDirectoryW(L"C:\\NSCSAVE\\slots"));
    return r;
}
// 6. FindFirstFile/FindNextFile: pola *.cpk tidak peka huruf; jumlah dan total ukuran (urutan bebas)
EXPORT u64 t_find(u64, u64) {
    FD d; void *h = FindFirstFileW(L"C:\\NSUNSC\\data\\*.cpk", &d); if (h == INV) return GetLastError() + 1000000;
    u64 n = 0, sz = 0, ro = 0; do { n++; sz += d.szLo; ro += (d.attr & 1); } while (FindNextFileW(h, &d));
    u32 e = GetLastError(); FindClose(h);
    void *h2 = FindFirstFileW(L"C:\\NSUNSC\\data\\*.xyz", &d); u32 e2 = GetLastError();
    return n * 1000000000ull + sz * 100 + ro * 10 + (e == 18) + (h2 == INV && e2 == 2) * 1000000;
}
// 7. atribut + direktori kerja
EXPORT u64 t_attrs(u64, u64) {
    u64 r = 0; wchar_t cwd[64];
    r = mix(r, GetFileAttributesW(L"C:\\NSUNSC\\data")); r = mix(r, GetFileAttributesW(L"C:\\NSUNSC\\data\\test.bin"));
    r = mix(r, GetFileAttributesW(L"C:\\NSUNSC\\data\\none")); r = mix(r, GetLastError());
    u32 need = GetCurrentDirectoryW(2, cwd); u32 n = GetCurrentDirectoryW(64, cwd); r = mix(mix(r, need), n);
    for (u32 i = 0; i < n; i++) r = mix(r, cwd[i]);
    void *dh = CreateFileW(L"C:\\NSUNSC\\data", GR, 0, 0, 3, 0, 0); r = mix(r, dh == INV);
    dh = CreateFileW(L"C:\\NSUNSC\\data", GR, 0, 0, 3, 0x02000000, 0); r = mix(r, dh != INV); CloseHandle(dh);
    return r;
}
// 8. empat thread membaca bagian berbeda dari file yang sama lewat handle masing-masing
static u64 g_part[4];
EXPORT u32 th_part(void *p) {
    u64 k = (u64)p; void *h = CreateFileW(L"C:\\NSUNSC\\data\\test.bin", GR, 1, 0, 3, 0, 0); if (h == INV) return 1;
    static u8 bufs[4][25000]; u32 got;
    for (int rep = 0; rep < 50; rep++) { SetFilePointerEx(h, (i64)(k * 25000), 0, 0); ReadFile(h, bufs[k], 25000, &got, 0); }
    g_part[k] = hashbuf(0xcbf29ce484222325ull, bufs[k], got); CloseHandle(h); return 0;
}
EXPORT u64 t_mtread(u64, u64) {
    void *h[4]; for (u64 i = 0; i < 4; i++) h[i] = CreateThread(0, 0, th_part, (void *)i, 0, 0);
    WaitForMultipleObjects(4, h, 1, 0xFFFFFFFFu); for (int i = 0; i < 4; i++) CloseHandle(h[i]);
    u64 r = 0; for (int i = 0; i < 4; i++) r = mix(r, g_part[i]); return r;
}
EXPORT u32 m7_entry() { return 0; }
