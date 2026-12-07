#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

BUILD_TYPE="Release"
BUILD_DIR="build"
CLEAN=0
RUN_TESTS=0
OPEN_APP=0
INSTALL_DEPS=1
JOBS="$(sysctl -n hw.ncpu 2>/dev/null || echo 8)"
APP_ARGS=()

usage() {
    cat <<'EOF'
Usage: ./build.sh [options] [-- <executable args...>]

Build Verhängnis (Metal backend) on macOS.

Options:
  --release            Build Release configuration (default)
  --debug              Build Debug configuration
  --relwithdebinfo     Build RelWithDebInfo configuration
  -B, --build-dir DIR  CMake build directory (default: build)
  -j, --jobs N         Parallel build jobs (default: hw.ncpu)
  -c, --clean          Remove build directory before configuring
  -t, --test           Run CTest suite (campaign & deathmatch checks)
  -r, --run, --open    Launch Verhaengnis.app after building
      --no-deps        Do not auto-install missing Homebrew dependencies
  -h, --help           Show this help message

Examples:
  ./build.sh
  ./build.sh --test
  ./build.sh --debug --run
  ./build.sh -- --capture frame.bmp --seed 173 --level 1 --frames 1
EOF
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --release)
            BUILD_TYPE="Release"
            shift
            ;;
        --debug)
            BUILD_TYPE="Debug"
            shift
            ;;
        --relwithdebinfo)
            BUILD_TYPE="RelWithDebInfo"
            shift
            ;;
        -B|--build-dir)
            [[ $# -ge 2 ]] || { echo "Error: $1 requires a directory argument." >&2; exit 1; }
            BUILD_DIR="$2"
            shift 2
            ;;
        -j|--jobs)
            [[ $# -ge 2 ]] || { echo "Error: $1 requires a number." >&2; exit 1; }
            JOBS="$2"
            shift 2
            ;;
        -c|--clean)
            CLEAN=1
            shift
            ;;
        -t|--test)
            RUN_TESTS=1
            shift
            ;;
        -r|--run|--open)
            OPEN_APP=1
            shift
            ;;
        --no-deps)
            INSTALL_DEPS=0
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        --)
            shift
            APP_ARGS=("$@")
            break
            ;;
        *)
            echo "Unknown option: $1" >&2
            usage >&2
            exit 1
            ;;
    esac
done

if [[ "$(uname -s)" != "Darwin" ]]; then
    echo "Error: build.sh is intended for macOS (Darwin)." >&2
    exit 1
fi

# Ensure Homebrew is on PATH even when invoked from non-login shells / IDEs.
if ! command -v brew >/dev/null 2>&1; then
    for candidate in /opt/homebrew/bin/brew /usr/local/bin/brew; do
        if [[ -x "$candidate" ]]; then
            eval "$("$candidate" shellenv)"
            break
        fi
    done
fi

BREW_PREFIX=""
if command -v brew >/dev/null 2>&1; then
    BREW_PREFIX="$(brew --prefix)"
    export PATH="$BREW_PREFIX/bin:$BREW_PREFIX/sbin:$PATH"
fi

if ! xcode-select -p >/dev/null 2>&1; then
    echo "Error: Xcode Command Line Tools are not installed. Run: xcode-select --install" >&2
    exit 1
fi

check_and_install_deps() {
    local missing=()

    command -v cmake >/dev/null 2>&1 || missing+=(cmake)
    command -v ninja >/dev/null 2>&1 || missing+=(ninja)
    if ! command -v glslangValidator >/dev/null 2>&1 && ! command -v glslang >/dev/null 2>&1; then
        missing+=(glslang)
    fi
    command -v spirv-cross >/dev/null 2>&1 || missing+=(spirv-cross)

    if [[ -n "$BREW_PREFIX" ]]; then
        [[ -d "$BREW_PREFIX/opt/sdl3" ]] || missing+=(sdl3)
        [[ -d "$BREW_PREFIX/opt/libpng" ]] || missing+=(libpng)
    fi

    if [[ ${#missing[@]} -gt 0 ]]; then
        if [[ "$INSTALL_DEPS" -eq 1 ]] && command -v brew >/dev/null 2>&1; then
            echo "==> Installing missing Homebrew packages: ${missing[*]}"
            brew install "${missing[@]}"
        else
            echo "Error: Missing required dependencies: ${missing[*]}" >&2
            echo "Install them with: brew install ${missing[*]}" >&2
            exit 1
        fi
    fi
}

check_and_install_deps

if [[ "$CLEAN" -eq 1 && -d "$BUILD_DIR" ]]; then
    echo "==> Cleaning $BUILD_DIR"
    rm -rf "$BUILD_DIR"
fi

CMAKE_ARGS=(
    -S "$SCRIPT_DIR"
    -B "$BUILD_DIR"
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE"
)

if command -v ninja >/dev/null 2>&1; then
    CMAKE_ARGS+=(-G Ninja)
fi

if [[ -n "$BREW_PREFIX" ]]; then
    CMAKE_ARGS+=(-DCMAKE_PREFIX_PATH="$BREW_PREFIX")
fi

echo "==> Configuring Verhängnis ($BUILD_TYPE) in $BUILD_DIR"
cmake "${CMAKE_ARGS[@]}"

echo "==> Building Verhängnis ($BUILD_TYPE, $JOBS jobs)"
cmake --build "$BUILD_DIR" --config "$BUILD_TYPE" --parallel "$JOBS"

APP_BUNDLE="$BUILD_DIR/bin/$BUILD_TYPE/Verhaengnis.app"
APP_EXEC="$APP_BUNDLE/Contents/MacOS/Verhaengnis"

echo "==> Built: $APP_BUNDLE"

if [[ "$RUN_TESTS" -eq 1 ]]; then
    echo "==> Running CTest checks"
    ctest --test-dir "$BUILD_DIR" --build-config "$BUILD_TYPE" --output-on-failure
fi

if [[ ${#APP_ARGS[@]} -gt 0 ]]; then
    echo "==> Running $APP_EXEC ${APP_ARGS[*]}"
    exec "$APP_EXEC" "${APP_ARGS[@]}"
elif [[ "$OPEN_APP" -eq 1 ]]; then
    echo "==> Launching $APP_BUNDLE"
    open "$APP_BUNDLE"
fi
