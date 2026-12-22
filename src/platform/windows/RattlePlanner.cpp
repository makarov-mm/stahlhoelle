#include "platform/windows/RattlePlanner.h"
#include "levels/Objectives.h"
#include "levels/generation/CampaignPlan.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#define NOGDI
#include <windows.h>
#include <array>
#include <cstdint>
#include <format>
#include <memory>
#include <mutex>
#include <print>
#include <stdexcept>
#include <system_error>

namespace campaign::rattle {
    namespace {
        struct Handle {
            HANDLE value{};
            Handle() = default;
            Handle(const Handle &) = delete;
            Handle &operator=(const Handle &) = delete;
            ~Handle() {
                if (value && value != INVALID_HANDLE_VALUE)
                    CloseHandle(value);
            }
        };

        [[noreturn]] void fail(const char *what) {
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), what);
        }

        // One request at a time, never on a frame tick. Closing the input sends EOF to the worker.
        using Packet = std::array<std::uint8_t, 512>;
        class Worker {
            Handle process, output, input;
            std::mutex pipe;

        public:
            explicit Worker(const std::filesystem::path &directory) {
                if (!std::filesystem::is_regular_file(directory / "stahl_plan"))
                    throw std::runtime_error("Missing stahl_plan next to the game. Run bash rattle/build.sh in WSL.");

                SECURITY_ATTRIBUTES attr{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
                Handle reader, writer, errors;
                if (!CreatePipe(&reader.value, &input.value, &attr, 4096) ||
                    !CreatePipe(&output.value, &writer.value, &attr, 4096) ||
                    !SetHandleInformation(input.value, HANDLE_FLAG_INHERIT, 0) ||
                    !SetHandleInformation(output.value, HANDLE_FLAG_INHERIT, 0))
                    fail("Create Rattle pipes");

                errors.value = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_WRITE | FILE_SHARE_READ, &attr,
                                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
                if (errors.value == INVALID_HANDLE_VALUE)
                    fail("Open Rattle error stream");

                wchar_t system[MAX_PATH];
                const UINT length = GetSystemDirectoryW(system, MAX_PATH);
                if (!length || length >= MAX_PATH)
                    fail("Locate WSL");
                const auto wsl = std::filesystem::path(system) / "wsl.exe";
                wchar_t command[] = L"wsl.exe -d Ubuntu-24.04 --exec ./stahl_plan";
                STARTUPINFOW startup{};
                startup.cb = sizeof(startup);
                startup.dwFlags = STARTF_USESTDHANDLES;
                startup.hStdInput = reader.value;
                startup.hStdOutput = writer.value;
                startup.hStdError = errors.value;
                PROCESS_INFORMATION child{};
                if (!CreateProcessW(wsl.c_str(), command, nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                                    directory.c_str(), &startup, &child))
                    fail("Start Rattle planner in WSL");
                process.value = child.hProcess;
                CloseHandle(child.hThread);
            }

            std::uint8_t query(const Packet &packet) {
                std::scoped_lock lock(pipe);
                DWORD written{};
                if (!WriteFile(input.value, packet.data(), static_cast<DWORD>(packet.size()), &written, nullptr) ||
                    written != packet.size())
                    throw std::runtime_error("Rattle planner stopped before reading the graph");
                const auto started = GetTickCount64();
                DWORD available{};
                for (;;) {
                    if (!PeekNamedPipe(output.value, nullptr, 0, nullptr, &available, nullptr))
                        throw std::runtime_error("Rattle planner stopped. Check Ubuntu-24.04 and run rattle/test_planner.py.");
                    if (available)
                        break;
                    const auto elapsed = GetTickCount64() - started;
                    if (elapsed >= 15000)
                        throw std::runtime_error("Rattle planner timed out");
                    if (elapsed < 16)
                        SwitchToThread();
                    else
                        Sleep(1);
                }
                std::uint8_t key{};
                DWORD received{};
                if (!ReadFile(output.value, &key, 1, &received, nullptr) || received != 1)
                    throw std::runtime_error("Incomplete Rattle planner reply");
                return key;
            }
        };

        std::unique_ptr<Worker> worker;
        bool compare{};
        std::size_t decisions{};
    } // namespace

    void enable(const std::filesystem::path &directory, bool check) {
        worker = std::make_unique<Worker>(directory);
        compare = check;
        decisions = 0;
    }

    bool checking() { return compare; }

    void report() {
        if (!decisions)
            throw std::logic_error("Campaign check never exercised the Rattle planner");
        std::println("Rattle matched native key placement on {} generated levels.", decisions);
    }

    std::optional<int> choose(const Plan &plan, std::size_t firstDoor, int firstStair) {
        if (!worker)
            return std::nullopt;

        Packet packet{};
        const auto count = plan.interior.size() + 3 + sector::stairsPerLevel;
        if (count > 128 || plan.links.size() > (packet.size() - 3) / 3)
            throw std::logic_error("Campaign graph exceeds Rattle packet limits");

        // Match the worker's local numbering without disturbing the RNG or candidate order.
        std::array<std::uint8_t, sector::count> index;
        index.fill(255);
        index.at(plan.start) = 0;
        index.at(plan.guard) = 1;
        index.at(plan.exit) = 2;
        std::uint8_t next = 3;
        for (const int id : plan.interior)
            index.at(id) = next++;
        for (int i = 0; i < sector::stairsPerLevel; ++i)
            index.at(firstStair + i) = next++;

        packet[0] = next;
        packet[1] = static_cast<std::uint8_t>(plan.interior.size());
        packet[2] = static_cast<std::uint8_t>(plan.links.size());
        for (std::size_t i = 0; i < plan.links.size(); ++i) {
            const auto &door = plan.links[i];
            packet[3 + i * 3] = index.at(door.a);
            packet[4 + i * 3] = index.at(door.b);
            packet[5 + i * 3] = kLocks[plan.stage].doors.test(firstDoor + i) ? 1 : 0;
        }
        const int reply = worker->query(packet);
        if (reply < 3 || reply >= 3 + packet[1])
            throw std::runtime_error(std::format("Rattle rejected the level {} graph (reply {})", plan.stage + 1, reply));
        if (compare)
            ++decisions;
        return plan.interior[reply - 3];
    }
} // namespace campaign::rattle
