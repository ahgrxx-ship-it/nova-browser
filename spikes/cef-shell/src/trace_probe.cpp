#include "trace_probe.h"
#include "profiles.h"
#include "include/cef_task.h"
#include "include/cef_trace.h"
#include <objbase.h>
#include <filesystem>
#include <string>
#include <utility>

namespace {
// Fixed, narrow categories: no network payloads, browser history or global ETW.
// A raw trace may still contain sensitive metadata; keep it local and isolated.
constexpr char kCategories[] =
    "toplevel,base,cc,gpu,viz,renderer.scheduler,disabled-by-default-cpu_profiler";

// Optional operator override (CPU-TRACE-01): allows separating the low-impact
// scheduler/compositor capture from the stack-sampling cpu_profiler, so the
// perturbation of stack sampling can be measured against a clean baseline.
const char* Categories() {
  static char buffer[1024];
  static const bool initialized = [] {
    const DWORD length =
        GetEnvironmentVariableA("NORT_TEST_TRACE_CATEGORIES", buffer, sizeof(buffer));
    if (length > 0 && length < sizeof(buffer)) return true;
    lstrcpynA(buffer, kCategories, sizeof(buffer));
    return true;
  }();
  return buffer;
}

// Optional capture duration override (default 20 s, bounded 1..120 s).
unsigned DurationSeconds() {
  wchar_t text[16]{};
  unsigned seconds = 20;
  const DWORD count = GetEnvironmentVariableW(L"NORT_TEST_TRACE_SECONDS", text, 16);
  if (count > 0 && count < 16) {
    wchar_t* end = nullptr;
    const auto value = wcstoul(text, &end, 10);
    if (end && !*end && value >= 1 && value <= 120) seconds = static_cast<unsigned>(value);
  }
  return seconds;
}

void Marker(const std::filesystem::path& dir, const wchar_t* name) {
  // The directory was exclusively created for this capture. Never overwrite an
  // existing marker or accept a user-supplied destination filename.
  const auto file=dir/name;
  const HANDLE handle=CreateFileW(file.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,
                                FILE_ATTRIBUTE_NORMAL,nullptr);
  if(handle!=INVALID_HANDLE_VALUE)CloseHandle(handle);
}

class Finished final : public CefEndTracingCallback {
 public:
  explicit Finished(std::filesystem::path dir) : dir_(std::move(dir)) {}
  void OnEndTracingComplete(const CefString& file) override {
    Marker(dir_,file.empty() ? L"failed-output" : L"complete");
  }
 private:
  const std::filesystem::path dir_;
  IMPLEMENT_REFCOUNTING(Finished);
};

void Stop(const std::filesystem::path& dir) {
  if(!CefEndTracing((dir/L"trace.json").wstring(),new Finished(dir)))
    Marker(dir,L"failed-stop");
}

class StopTask final : public CefTask {
 public:
  explicit StopTask(std::filesystem::path dir) : dir_(std::move(dir)) {}
  void Execute() override { Stop(dir_); }
 private:
  const std::filesystem::path dir_;
  IMPLEMENT_REFCOUNTING(StopTask);
};

class Started final : public CefCompletionCallback {
 public:
  explicit Started(std::filesystem::path dir) : dir_(std::move(dir)) {}
  void OnComplete() override {
    Marker(dir_,L"started");
    // One delayed task, no polling timer or continuous background job. The stop
    // request can run late if the UI is blocked; this is not a hard time limit.
    if(!CefPostDelayedTask(TID_UI,new StopTask(dir_),
                           static_cast<std::int64_t>(DurationSeconds())*1000))
      Stop(dir_);
  }
 private:
  const std::filesystem::path dir_;
  IMPLEMENT_REFCOUNTING(Started);
};

class BeginTask final : public CefTask {
 public:
  explicit BeginTask(std::filesystem::path dir) : dir_(std::move(dir)) {}
  void Execute() override {
    if(!CefBeginTracing(Categories(),new Started(dir_)))Marker(dir_,L"failed-start");
  }
 private:
  const std::filesystem::path dir_;
  IMPLEMENT_REFCOUNTING(BeginTask);
};
}

void StartNortTraceProbe() {
  wchar_t enabled[2]{}, root[32768]{};
  if(GetEnvironmentVariableW(L"NORT_TEST_TRACE",enabled,2)!=1 || enabled[0]!=L'1' ||
     !UseTemporaryEngine())return;
  const DWORD length=GetEnvironmentVariableW(L"NORT_TEST_STORAGE_ROOT",root,32768);
  if(!length || length>=32768 || !std::filesystem::path(root).is_absolute())return;
  GUID id{};wchar_t text[40]{};
  if(FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id,text,40))return;
  const auto dir=CurrentProfile()/(std::wstring(L"nort-trace-")+text);
  std::error_code error;
  if(!std::filesystem::create_directory(dir,error))return;
  // Optional preparation delay only inside this explicitly isolated probe.
  // Allows the operator to start a real workload before the bounded capture.
  wchar_t delay_text[5]{};unsigned delay=0;
  const DWORD count=GetEnvironmentVariableW(L"NORT_TEST_TRACE_DELAY_SECONDS",delay_text,5);
  if(count>0 && count<5) {
    wchar_t* end=nullptr;const auto value=wcstoul(delay_text,&end,10);
    if(end && !*end && value<=120)delay=static_cast<unsigned>(value);
  }
  if(!CefPostDelayedTask(TID_UI,new BeginTask(dir),static_cast<std::int64_t>(delay)*1000))
    Marker(dir,L"failed-schedule");
}
