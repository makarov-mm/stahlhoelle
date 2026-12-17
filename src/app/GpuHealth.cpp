#include "app/GpuHealth.h"

#include <fstream>
#include <locale>
#include <sstream>
#include <system_error>
#include <utility>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

GpuHealth::GpuHealth(fs::path directory) : directory_(std::move(directory)) {
    if (directory_.empty())
        return;

    std::error_code ec;
    fs::create_directories(directory_, ec);
    const fs::path lockFile = directory_ / L"gpu_health.lock";
#ifdef _WIN32
    const HANDLE handle = CreateFileW(lockFile.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS,
                                      FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE, nullptr);

    if (handle != INVALID_HANDLE_VALUE)
        lock_ = handle;
#else
    lockFd_ = ::open(lockFile.c_str(), O_CREAT | O_WRONLY | O_CLOEXEC, 0600);

    if (lockFd_ >= 0 && flock(lockFd_, LOCK_EX | LOCK_NB) != 0) {
        ::close(lockFd_);
        lockFd_ = -1;
    }
#endif

    std::ifstream in(state_file());
    in.imbue(std::locale::classic());
    std::string line;

    while (std::getline(in, line)) {
        std::istringstream row(line);
        std::string verdict, key;

        if (!(row >> verdict >> key))
            continue;

        if (verdict == "ok")
            verdicts_[key] = Verdict::Good;

        else if (verdict == "failed")
            verdicts_[key] = Verdict::Failed;
    }
}

GpuHealth::~GpuHealth() {
#ifdef _WIN32
    if (lock_)
        CloseHandle(lock_);
#else
    if (lockFd_ >= 0)
        ::close(lockFd_);
#endif
}

bool GpuHealth::persistent() const {
#ifdef _WIN32
    return lock_ != nullptr;
#else
    return lockFd_ >= 0;
#endif
}

fs::path GpuHealth::state_file() const {
    return directory_ / L"gpu_health.cfg";
}

fs::path GpuHealth::probe_file() const {
    return directory_ / L"rt_probe.lock";
}

bool GpuHealth::recover_from_crash() {
    if (!persistent())
        return false;

    std::ifstream in(probe_file());
    std::string key;
    const bool found = static_cast<bool>(in >> key);
    in.close();
    std::error_code ec;
    fs::remove(probe_file(), ec);

    if (!found)
        return false;

    verdicts_[key] = Verdict::Failed;
    save();
    return true;
}

GpuHealth::Verdict GpuHealth::verdict(std::string_view key) const {
    const auto it = verdicts_.find(key);
    return it == verdicts_.end() ? Verdict::Unknown : it->second;
}

void GpuHealth::begin_probe(std::string_view key) {
    probeKey_ = key;

    if (!persistent())
        return;

    std::error_code ec;
    fs::create_directories(directory_, ec);
    std::ofstream out(probe_file(), std::ios::trunc);
    out << probeKey_ << '\n';
    out.flush();
}

void GpuHealth::confirm() {
    if (probeKey_.empty())
        return;

    verdicts_[probeKey_] = Verdict::Good;
    probeKey_.clear();
    save();
    std::error_code ec;

    if (persistent())
        fs::remove(probe_file(), ec);
}

void GpuHealth::mark_failed(std::string_view key) {
    if (key.empty())
        return;

    verdicts_[std::string{key}] = Verdict::Failed;

    if (probeKey_ == key)
        probeKey_.clear();

    save();
    std::error_code ec;

    if (persistent())
        fs::remove(probe_file(), ec);
}

bool GpuHealth::allow_retry(std::string_view key) {
    if (const auto it = verdicts_.find(key); it != verdicts_.end())
        verdicts_.erase(it);

    return save();
}

void GpuHealth::end_session() {
    probeKey_.clear();
    std::error_code ec;

    if (persistent())
        fs::remove(probe_file(), ec);
}

bool GpuHealth::save() const {
    if (!persistent())
        return false;

    std::error_code ec;
    fs::create_directories(directory_, ec);
    fs::path tmp = state_file();
    tmp += L".tmp";

    {
        std::ofstream out(tmp, std::ios::trunc);
        out.imbue(std::locale::classic());

        for (const auto &[key, verdict] : verdicts_)
            if (verdict != Verdict::Unknown)
                out << (verdict == Verdict::Good ? "ok " : "failed ") << key << '\n';

        out.flush();

        if (!out)
            return false;
    }

    fs::rename(tmp, state_file(), ec);

    if (ec) {
        fs::remove(state_file(), ec);
        fs::rename(tmp, state_file(), ec);
    }

    return !ec;
}
