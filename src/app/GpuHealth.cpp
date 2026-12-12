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
    std::ifstream in(stateFile());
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

fs::path GpuHealth::stateFile() const { return directory_ / L"gpu_health.cfg"; }
fs::path GpuHealth::probeFile() const { return directory_ / L"rt_probe.lock"; }

bool GpuHealth::recoverFromCrash() {
    if (directory_.empty())
        return false;
    std::ifstream in(probeFile());
    std::string key;
    const bool found = static_cast<bool>(in >> key);
    in.close();
    std::error_code ec;
    fs::remove(probeFile(), ec);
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

void GpuHealth::beginProbe(std::string_view key) {
    probeKey_ = key;
    if (directory_.empty())
        return;
    std::error_code ec;
    fs::create_directories(directory_, ec);
    std::ofstream out(probeFile(), std::ios::trunc);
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
        fs::remove(probeFile(), ec);
}

void GpuHealth::markFailed(std::string_view key) {
    if (key.empty())
        return;
    verdicts_[std::string{key}] = Verdict::Failed;
    if (probeKey_ == key)
        probeKey_.clear();
    save();
    std::error_code ec;
    if (!directory_.empty())
        fs::remove(probeFile(), ec);
}

void GpuHealth::endSession() {
    probeKey_.clear();
    std::error_code ec;
    if (!directory_.empty())
        fs::remove(probeFile(), ec);
}

void GpuHealth::save() const {
    if (directory_.empty())
        return;
    std::error_code ec;
    fs::create_directories(directory_, ec);
    fs::path tmp = stateFile();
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
    fs::rename(tmp, stateFile(), ec);
    if (ec) {
        fs::remove(stateFile(), ec);
        fs::rename(tmp, stateFile(), ec);
    }
}
