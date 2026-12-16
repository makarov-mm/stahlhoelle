#include "app/GpuHealth.h"

#include <fstream>
#include <locale>
#include <sstream>
#include <system_error>
#include <utility>

namespace fs = std::filesystem;

GpuHealth::GpuHealth(fs::path directory) : directory_(std::move(directory)) {
    if (directory_.empty())
        return;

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

fs::path GpuHealth::state_file() const {
    return directory_ / L"gpu_health.cfg";
}

fs::path GpuHealth::probe_file() const {
    return directory_ / L"rt_probe.lock";
}

bool GpuHealth::recover_from_crash() {
    if (directory_.empty())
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

    if (directory_.empty())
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

    if (!directory_.empty())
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

    if (!directory_.empty())
        fs::remove(probe_file(), ec);
}

void GpuHealth::end_session() {
    probeKey_.clear();
    std::error_code ec;

    if (!directory_.empty())
        fs::remove(probe_file(), ec);
}

void GpuHealth::save() const {
    if (directory_.empty())
        return;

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
            return;
    }

    fs::rename(tmp, state_file(), ec);

    if (ec) {
        fs::remove(state_file(), ec);
        fs::rename(tmp, state_file(), ec);
    }
}
