#include "storage/Records.h"
#include <algorithm>
#include <format>
#include <fstream>

void Records::load(const std::filesystem::path &directory) {
    if (directory.empty())
        return;
    std::ifstream file(directory / "records.cfg");
    Records data;
    std::string header;
    if (!(file >> header >> data.kills >> data.waves >> data.floors >> data.victories >> data.day >> data.dailyBest) ||
        header != "STAHLHOELLE-1")
        return;
    for (auto &value : data.best)
        if (!(file >> value))
            return;
    *this = data;
}

bool Records::save(const std::filesystem::path &directory) {
    if (!dirty)
        return true;
    if (directory.empty())
        return false;
    std::error_code ec;
    std::filesystem::create_directories(directory, ec);
    if (ec)
        return false;
    const auto temp = directory / "records.tmp";
    std::ofstream out(temp, std::ios::trunc);
    out << "STAHLHOELLE-1 " << kills << ' ' << waves << ' ' << floors << ' ' << victories << ' ' << day << ' '
        << dailyBest;
    for (unsigned value : best)
        out << ' ' << value;
    out << '\n';
    out.close();
    if (!out)
        return false;
    std::filesystem::rename(temp, directory / "records.cfg", ec);
    if (ec)
        return false;
    dirty = false;
    return true;
}

void Records::record(const Challenge &run, unsigned score, bool won) {
    if (!run.active())
        return;
    if (run.type == GameType::Survival)
        waves = std::max(waves, run.cleared);
    if (run.type == GameType::Expedition)
        floors = std::max(floors, run.cleared);
    if (run.type == GameType::Daily) {
        if (day != run.seed)
            dailyBest = 0;
        day = run.seed;
        dailyBest = std::max(dailyBest, score);
    }
    auto &high = best[static_cast<unsigned>(run.type)];
    high = std::max(high, score);
    victories += won;
    dirty = true;
}

bool Records::unlocked(Modifier mod) const {
    switch (mod) {
    case Modifier::Leech:
        return kills >= 25;
    case Modifier::FastHands:
        return waves >= 3;
    case Modifier::IronSkin:
        return floors >= 2;
    default:
        return true;
    }
}

Modifier Records::cycle(Modifier mod, int step) const {
    constexpr int n = static_cast<int>(kModifiers.size());
    do {
        mod = static_cast<Modifier>((int(mod) + n + (step < 0 ? -1 : 1)) % n);
    } while (!unlocked(mod));
    return mod;
}

std::vector<std::string> Records::lines() const {
    std::vector<std::string> rows{"PERSONAL BESTS"};
    for (std::size_t i = 0; i < best.size(); ++i)
        rows.push_back(std::format("{:<20}{:>9}", kModes[i], best[i]));
    rows.push_back(std::format("TODAY UTC {:>19}", day == Challenge::today() ? dailyBest : 0));
    rows.push_back(std::format("KILLS {}   WINS {}", kills, victories));
    rows.push_back(std::format("WAVES {}   FLOORS {}", waves, floors));
    rows.emplace_back("ACHIEVEMENTS / MODIFIERS");
    const std::array goals{"25 KILLS", "3 WAVES", "2 FLOORS"};
    for (int i = 1; i < int(kModifiers.size()); ++i)
        rows.push_back(std::format("{:<14} {:>12}", kModifiers[i], unlocked(Modifier(i)) ? "UNLOCKED" : goals[i - 1]));
    return rows;
}
