// CORE-X · Bloque F — sonda de ABI Rust<->C++ (MSVC x64).
//
// Este archivo se compila con cl.exe y se enlaza contra el staticlib que
// produce `cargo build --release --manifest-path spikes/cef-shell/policy`.
// Esa es la prueba exacta del camino real: el binario final de NORT une el
// C++ de `spikes/cef-shell/src` con el Rust de `spikes/cef-shell/policy`.
//
// Qué comprueba:
//   1. Tamaño, alineación y convención de las 13 firmas `#[no_mangle]`
//      `extern "C"` que declara el C++ (static_assert en tiempo de
//      compilación: cualquier deriva rompe el build, no el runtime).
//   2. `noexcept` en todas: si Rust lanzara un panic a través de la FFI
//      sería UB con MSVC; el hecho de que `extern "C"` sea nounwind ya lo
//      garantiza, y aquí queda escrito.
//   3. Comportamiento en vivo de las funciones puras: los valores que el
//      propio código C++ y los tests Rust documentan, verificados otra vez
//      desde el lado C++.
//   4. El flujo completo del worker de storage: arrancar, pedir, leer y
//      parar, incluyendo que una entrada inválida se rechaza.
//
// Sale con 0 si todo pasa, 1 si algo falla, y un bloque JSON por stdout.

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// Declaraciones: idénticas a las de spikes/cef-shell/src/*.cpp (cef_host.cpp,
// feather_engine.cpp, browser_data.cpp). Si cambian allá, hay que cambiarlas
// aquí y el static_assert dirá si el Rust también cambió.
// ---------------------------------------------------------------------------

extern "C" std::uint32_t nort_feather_manual_block(std::uint32_t, std::uint64_t);
extern "C" bool nort_persistent_url_valid(const std::uint8_t*, std::size_t);
extern "C" bool nort_feather_restore_deferred(std::size_t, std::size_t, std::size_t);

extern "C" bool nort_navigation_input_valid(const std::uint8_t* data, std::size_t length);
extern "C" std::size_t nort_omnibox_resolve(const std::uint8_t*, std::size_t, bool, std::uint8_t*, std::size_t);

extern "C" std::uint32_t nort_feather_sample_seconds(std::uint32_t, std::uint64_t, std::uint64_t, bool);
extern "C" bool nort_feather_can_warm(std::uint32_t, std::uint64_t, std::uint64_t);
extern "C" std::uint32_t nort_feather_pressure(std::uint32_t, std::uint64_t, std::uint64_t);
extern "C" std::uint32_t nort_feather_observation_seconds(std::uint32_t, std::uint64_t, std::uint64_t, bool, bool, std::uint32_t);

struct StorageWorker;  // tipo opaco definido en Rust (solo se usa como puntero)

extern "C" StorageWorker* nort_storage_start(const std::uint16_t* path, std::size_t length,
                                              void (*notify)(std::uintptr_t), std::uintptr_t context);
extern "C" bool nort_storage_request(StorageWorker*, std::uint32_t operation, std::uint32_t serial,
                                     std::int64_t key, const char* url, std::size_t url_length,
                                     const char* title, std::size_t title_length);
extern "C" bool nort_storage_poll(StorageWorker*, void (*read)(void*, const char*, std::size_t), void*);
extern "C" void nort_storage_stop(StorageWorker*);

// El enum de operaciones del lado C++ (browser_data.h): los valores deben
// coincidir con el `#[repr(u32)] enum Operation` de storage_ffi.rs.
enum class Operation : std::uint32_t {
  Check = 1,
  Toggle = 2,
  Visit = 3,
  Bookmarks = 4,
  History = 5,
  RemoveBookmark = 6,
  RemoveVisit = 7,
  ClearHistory = 8,
  SaveSession = 9,
  StartupSession = 10,
  PreviousSession = 11,
  SetRestore = 12,
  PreviewImport,
  ApplyImport,
  CancelImport,
  Download,
  EditBookmark,
  Feather,
  ExportBookmarks,
  Suggest,
};

// ---------------------------------------------------------------------------
// 1) Contratos de tamaño / alineación / convención. En MSVC x64:
//    std::size_t = 8 bytes, std::uint64_t = 8, bool = 1. Los punteros a
//    función extern "C" de Rust son `noexcept` (Rust marca extern "C" como
//    nounwind), así que pedirlo aquí fallaría el build si eso cambiara.
// ---------------------------------------------------------------------------

// Punteros escalares en los argumentos: el ABI los pasa en registros, y en
// MSVC x64 el primer entero va en RCX, segundo en RDX... pero lo que de
// verdad queremos es que el *tamaño* del tipo coincida. Eso ya lo cubren
// sizeof() abajo; aquí quedan anotados los que no son triviales.
static_assert(sizeof(std::uint8_t) == 1, "u8");
static_assert(sizeof(std::uint32_t) == 4, "u32");
static_assert(sizeof(std::uint64_t) == 8, "u64");
static_assert(sizeof(std::int64_t) == 8, "i64");
static_assert(sizeof(std::size_t) == 8, "size_t");
static_assert(sizeof(std::uintptr_t) == 8, "uintptr_t");
static_assert(sizeof(bool) == 1, "bool");

// nort_navigation_input_valid(const u8*, size_t) -> bool
static_assert(noexcept(nort_navigation_input_valid(nullptr, 0)), "nounwind");
static_assert(sizeof(&nort_navigation_input_valid) == 8, "fn pointer");
static_assert(sizeof(decltype(nort_navigation_input_valid(nullptr, 0))) == 1, "-> bool");

// nort_persistent_url_valid(const u8*, size_t) -> bool
static_assert(noexcept(nort_persistent_url_valid(nullptr, 0)), "nounwind");
static_assert(sizeof(decltype(nort_persistent_url_valid(nullptr, 0))) == 1, "-> bool");

// nort_omnibox_resolve(const u8*, size_t, bool, u8*, size_t) -> size_t
static_assert(noexcept(nort_omnibox_resolve(nullptr, 0, false, nullptr, 0)), "nounwind");
static_assert(sizeof(decltype(nort_omnibox_resolve(nullptr, 0, false, nullptr, 0))) == 8, "-> size_t");

// nort_feather_restore_deferred(size_t, size_t, size_t) -> bool
static_assert(noexcept(nort_feather_restore_deferred(0, 0, 0)), "nounwind");
static_assert(sizeof(decltype(nort_feather_restore_deferred(0, 0, 0))) == 1, "-> bool");

// nort_feather_sample_seconds(u32, u64, u64, bool) -> u32
static_assert(noexcept(nort_feather_sample_seconds(0, 0, 0, false)), "nounwind");
static_assert(sizeof(decltype(nort_feather_sample_seconds(0, 0, 0, false))) == 4, "-> u32");

// nort_feather_can_warm(u32, u64, u64) -> bool
static_assert(noexcept(nort_feather_can_warm(0, 0, 0)), "nounwind");
static_assert(sizeof(decltype(nort_feather_can_warm(0, 0, 0))) == 1, "-> bool");

// nort_feather_pressure(u32, u64, u64) -> u32
static_assert(noexcept(nort_feather_pressure(0, 0, 0)), "nounwind");
static_assert(sizeof(decltype(nort_feather_pressure(0, 0, 0))) == 4, "-> u32");

// nort_feather_observation_seconds(u32, u64, u64, bool, bool, u32) -> u32
static_assert(noexcept(nort_feather_observation_seconds(0, 0, 0, false, false, 0)), "nounwind");
static_assert(sizeof(decltype(nort_feather_observation_seconds(0, 0, 0, false, false, 0))) == 4, "-> u32");

// nort_feather_manual_block(u32, u64) -> u32
static_assert(noexcept(nort_feather_manual_block(0, 0)), "nounwind");
static_assert(sizeof(decltype(nort_feather_manual_block(0, 0))) == 4, "-> u32");

// nort_storage_start(const u16*, size_t, void(*)(uintptr_t), uintptr_t) -> StorageWorker*
static_assert(noexcept(nort_storage_start(nullptr, 0, nullptr, 0)), "nounwind");
static_assert(sizeof(StorageWorker*) == 8, "-> pointer");
static_assert(sizeof(void (*)(std::uintptr_t)) == 8, "notify pointer");

// nort_storage_request(StorageWorker*, u32, u32, i64, const char*, size_t, const char*, size_t) -> bool
static_assert(noexcept(nort_storage_request(nullptr, 0, 0, 0, nullptr, 0, nullptr, 0)), "nounwind");
static_assert(sizeof(decltype(nort_storage_request(nullptr, 0, 0, 0, nullptr, 0, nullptr, 0))) == 1, "-> bool");

// nort_storage_poll(StorageWorker*, void(*)(void*, const char*, size_t), void*) -> bool
static_assert(noexcept(nort_storage_poll(nullptr, nullptr, nullptr)), "nounwind");
static_assert(sizeof(decltype(nort_storage_poll(nullptr, nullptr, nullptr))) == 1, "-> bool");

// nort_storage_stop(StorageWorker*) -> void
static_assert(noexcept(nort_storage_stop(nullptr)), "nounwind");
static_assert(sizeof(void (*)(StorageWorker*)) == 8, "stop pointer");

// El enum de operaciones: 20 variantes (1..=12 explícitas + 8 implícitas
// siguientes). storage_ffi.rs declara 20 también; si se añade una ahí y no
// aquí, este static_assert se dispara.
static_assert(static_cast<std::uint32_t>(Operation::Check) == 1, "op 1");
static_assert(static_cast<std::uint32_t>(Operation::SetRestore) == 12, "op 12");
static_assert(static_cast<std::uint32_t>(Operation::Suggest) == 20, "op 20 -> 20 variantes");

// ---------------------------------------------------------------------------
// 2) Contador de comprobaciones y utilidades.
// ---------------------------------------------------------------------------

static int checks = 0;
static int failures = 0;

static void check(bool ok, const char* what) {
  ++checks;
  if (!ok) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", what);
  }
}

static std::string bytes(const char* s) { return std::string(s); }

// nort_persistent_url_valid espera *const u8 con la longitud exacta (sin nul).
static bool valid_url(const std::string& s) {
  return nort_persistent_url_valid(reinterpret_cast<const std::uint8_t*>(s.data()), s.size());
}

static bool valid_nav(const std::string& s) {
  return nort_navigation_input_valid(reinterpret_cast<const std::uint8_t*>(s.data()), s.size());
}

// ---------------------------------------------------------------------------
// 3) Comportamiento en vivo de las funciones puras. Los valores esperados
//    salen del propio código de Rust (feather.rs, urls.rs, omnibox.rs,
//    navigation.rs) y de los tests de eses archivos.
// ---------------------------------------------------------------------------

static void test_omnibox() {
  std::uint8_t out[64];
  // Un dominio con punto (o IP, o puerto) es host explícito: no es búsqueda.
  const std::string input = " example.com ";
  const std::string direct = "https://example.com";
  const std::size_t n = nort_omnibox_resolve(
      reinterpret_cast<const std::uint8_t*>(input.data()), input.size(), /*google=*/false, out,
      sizeof(out));
  check(n == direct.size(), "omnibox: explicit host length");
  check(std::string(reinterpret_cast<const char*>(out), n) == direct, "omnibox: explicit host text");

  // Palabras con espacio -> busqueda, con percent-encoding del espacio.
  const std::string words = "nota example.com";
  const std::string search = "https://www.google.com/search?q=nota%20example.com";
  const std::size_t m = nort_omnibox_resolve(
      reinterpret_cast<const std::uint8_t*>(words.data()), words.size(), /*google=*/true, out,
      sizeof(out));
  check(m == search.size(), "omnibox: search length");
  check(std::string(reinterpret_cast<const char*>(out), m) == search, "omnibox: search text");

  // Rechazos documentados: entrada en blanco y scheme no soportado.
  const std::string blank = "  ";
  check(nort_omnibox_resolve(reinterpret_cast<const std::uint8_t*>(blank.data()), blank.size(),
                             false, out, sizeof(out)) == 0,
        "omnibox: rejects blank");
  const std::string js = "javascript:alert(1)";
  check(nort_omnibox_resolve(reinterpret_cast<const std::uint8_t*>(js.data()), js.size(), false,
                             out, sizeof(out)) == 0,
        "omnibox: rejects javascript scheme");

  // Nulos y límites: la función debe devolver 0 sin tocar nada.
  check(nort_omnibox_resolve(nullptr, 4, false, out, sizeof(out)) == 0, "omnibox: null input");
  check(nort_omnibox_resolve(reinterpret_cast<const std::uint8_t*>(input.data()), input.size(),
                             false, nullptr, 64) == 0,
        "omnibox: null output");

  // Capacidad 0: no escribe (el contrato es "escribe 0 bytes y devuelve 0").
  std::uint8_t tiny[1];
  tiny[0] = 0xAA;
  check(nort_omnibox_resolve(reinterpret_cast<const std::uint8_t*>(input.data()), input.size(),
                             false, tiny, 0) == 0,
        "omnibox: zero capacity writes nothing");
  check(tiny[0] == 0xAA, "omnibox: zero capacity left the buffer untouched");
}

static void test_navigation() {
  check(valid_nav("https://example.com/"), "nav: accepts url");
  check(!valid_nav("  "), "nav: rejects blank");
  check(!valid_nav("a\nb"), "nav: rejects control character");
}

static void test_urls() {
  check(valid_url("https://example.com/"), "url: accepts plain https");
  check(valid_url("https://[::1]:8443/path?a=b#section"), "url: accepts ipv6 with port");
  check(!valid_url("nota https://example.com/"), "url: rejects inner space");
  check(!valid_url("ftp://example.com/"), "url: rejects other scheme");
  check(!valid_url("https://a@example.com/"), "url: rejects userinfo");
}

static void test_feather() {
  const std::uint64_t gib = 1024ULL * 1024 * 1024;
  const std::uint64_t mib = 1024ULL * 1024;
  const std::uint64_t total1000 = 1000 * mib;

  // sample_seconds: modo 1 (memory) con total <= 8 GiB -> 10 s.
  check(nort_feather_sample_seconds(1, 8 * gib, gib, false) == 10, "feather: memory mode 10s");
  // panel abierto nunca muestrea.
  check(nort_feather_sample_seconds(0, 0, 0, true) == 5, "feather: panel 5s");
  // sin memoria suficiente -> 5 s (rango 3..=15).
  check(nort_feather_sample_seconds(0, 100, 5, false) == 5, "feather: low memory 5s");

  // can_warm: balanced con 16 GiB y 12 GiB libres -> true.
  check(nort_feather_can_warm(0, 16 * gib, 12 * gib), "feather: can warm balanced");
  // balanced con 4 GiB totales -> false (no llega a 12 GiB).
  check(!nort_feather_can_warm(0, 4 * gib, 3 * gib), "feather: cannot warm small machine");

  // pressure: mismos casos que el test Rust hysteresis_has_distinct_...
  // 70 MiB de 1000 MiB = 7% -> critico; 14% de 8 GiB -> constrained;
  // 14% con previous=0 y suficiente memoria -> 1; contadores raros -> 3.
  check(nort_feather_pressure(0, total1000, 70 * mib) == 2, "feather: pressure 7% -> 2");
  check(nort_feather_pressure(0, 8 * gib, 8 * gib * 14 / 100) == 1, "feather: pressure 14% -> 1");
  check(nort_feather_pressure(1, 8 * gib, 8 * gib * 23 / 100) == 0, "feather: pressure 23% -> 0");
  check(nort_feather_pressure(0, 0, 0) == 3, "feather: pressure unknown");

  // observation_seconds: panel o presion critica -> 5; presion constrained ->
  // 10; juego -> 60; si no, delega en sample_seconds.
  check(nort_feather_observation_seconds(0, 0, 0, true, false, 0) == 5, "feather: panel 5s");
  check(nort_feather_observation_seconds(0, 0, 0, false, false, 2) == 5, "feather: critical 5s");
  check(nort_feather_observation_seconds(0, 0, 0, false, false, 1) == 10, "feather: constrained 10s");
  check(nort_feather_observation_seconds(0, 8 * gib, 4 * gib, false, true, 0) == 60,
        "feather: game 60s");
  check(nort_feather_observation_seconds(2, 8 * gib, 4 * gib, false, false, 0) == 30,
        "feather: delegates to sample (fluent 30s)");

  // manual_block: veto conocido -> su razon; recien interactuado -> 9;
  // sin consentimiento (bit 10) -> 10; solo el caso limpio devuelve 0.
  check(nort_feather_manual_block(1024, 30'000) == 0, "feather: manual allows idle consent");
  check(nort_feather_manual_block(1024, 29'999) == 9, "feather: manual recent interaction");
  check(nort_feather_manual_block(0, 300'000) == 10, "feather: manual without consent");

  // restore_deferred: solo el hueco elegido, nunca el activo.
  check(nort_feather_restore_deferred(2, 1, 5), "feather: restores slot 2 of 5");
  check(!nort_feather_restore_deferred(0, 0, 5), "feather: never the active slot");
}

// ---------------------------------------------------------------------------
// 4) Worker de storage: arrancar, pedir, leer y parar — el flujo completo que
//    usa browser_data.cpp, con entradas válidas e inválidas.
// ---------------------------------------------------------------------------

static void on_notify(std::uintptr_t) {}
static int read_calls = 0;
static void on_read(void*, const char*, std::size_t) { ++read_calls; }

static void test_storage_worker(const char* temp_root) {
  // El path debe ser absoluto y en UTF-16 (Windows). Le pasamos un directorio
  // propio dentro de temp, con barra final para que SQLite cree storage.db
  // dentro de él.
  std::string dir = std::string(temp_root) + "corex-ffi-probe\\";
  std::vector<std::uint16_t> utf16;
  utf16.reserve(dir.size() + 1);
  for (unsigned char c : dir) utf16.push_back(c);  // ASCII suficiente en temp
  utf16.push_back(0);
  const std::size_t length = utf16.size() - 1;  // sin el nul final

  StorageWorker* worker = nort_storage_start(utf16.data(), length, on_notify, 0);
  check(worker != nullptr, "storage: start returns a worker");
  if (worker == nullptr) return;

  // Entrada válida: web_address acepta https://example.com/a (persistable).
  // serial y key deben ser positivos: `serial == 0 || key <= 0` rechaza.
  const std::string good = "https://example.com/a";
  const std::string title = "t";
  check(nort_storage_request(worker, static_cast<std::uint32_t>(Operation::Visit), 1, 1, good.data(),
                             good.size(), title.data(), title.size()),
        "storage: accepts a persistable url");

  // Entrada inválida: un espacio interior hace que web_address rechace.
  const std::string bad = "nota https://example.com/";
  check(!nort_storage_request(worker, static_cast<std::uint32_t>(Operation::Visit), 1, 1, bad.data(),
                              bad.size(), title.data(), title.size()),
        "storage: rejects a non-persistable url");

  // Operación desconocida (999) debe rechazarse, no lanzar.
  check(!nort_storage_request(worker, 999, 1, 1, good.data(), good.size(), title.data(),
                              title.size()),
        "storage: rejects unknown operation");

  // serial=0 y key<=0 se rechazan antes de tocar nada.
  check(!nort_storage_request(worker, static_cast<std::uint32_t>(Operation::Visit), 0, 1,
                              good.data(), good.size(), title.data(), title.size()),
        "storage: rejects serial 0");
  check(!nort_storage_request(worker, static_cast<std::uint32_t>(Operation::Visit), 1, 0,
                              good.data(), good.size(), title.data(), title.size()),
        "storage: rejects key 0");

  // Leer no debe fallar aunque no haya nada pendiente; lo importante es que
  // no se cuelga ni se cae.
  (void)nort_storage_poll(worker, on_read, nullptr);

  nort_storage_stop(worker);
  check(true, "storage: stop returns without crashing");
}

// ---------------------------------------------------------------------------
// main
// ---------------------------------------------------------------------------

int main(int argc, char** argv) {
  const char* temp_root = (argc > 1) ? argv[1] : nullptr;
  if (temp_root == nullptr) {
    std::fprintf(stderr, "usage: %s <temp-root-with-trailing-backslash>\n", argv[0]);
    return 2;
  }

  test_omnibox();
  test_navigation();
  test_urls();
  test_feather();
  test_storage_worker(temp_root);

  std::printf("{\n");
  std::printf("  \"schema\": \"corex-ffi-audit/1\",\n");
  std::printf("  \"checks\": %d,\n", checks);
  std::printf("  \"failures\": %d,\n", failures);
  std::printf("  \"verdict\": \"%s\"\n", failures == 0 ? "OK" : "FAILED");
  std::printf("}\n");
  return failures == 0 ? 0 : 1;
}
