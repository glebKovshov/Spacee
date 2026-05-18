#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "${script_dir}/.." && pwd)"

qt_version="5.9.9"
qt_root="${repo_root}/qt"

detect_default_kit() {
    case "$(uname -s)" in
        Darwin) printf '%s\n' "clang_64" ;;
        Linux) printf '%s\n' "gcc_64" ;;
        *)
            echo "Unsupported Unix platform: $(uname -s)" >&2
            exit 1
            ;;
    esac
}

kit="${1:-$(detect_default_kit)}"

if [[ "${kit}" == "auto" ]]; then
    kit="$(detect_default_kit)"
fi

if [[ "${kit}" == "msvc_64" ]]; then
    echo "Use scripts/setup-qt-windows.ps1 for the Windows msvc_64 kit." >&2
    exit 1
fi

if command -v 7zz >/dev/null 2>&1; then
    sevenzip="7zz"
elif command -v 7z >/dev/null 2>&1; then
    sevenzip="7z"
else
    echo "Install 7-Zip first. On macOS: brew install sevenzip. On Linux: install p7zip/7zip." >&2
    exit 1
fi

assert_in_qt_root() {
    local path="$1"
    local resolved
    resolved="$(cd "$(dirname "${path}")" && pwd)/$(basename "${path}")"

    case "${resolved}" in
        "${qt_root}"/*) ;;
        *)
            echo "Refusing to operate outside qt root: ${resolved}" >&2
            exit 1
            ;;
    esac
}

kit_platform() {
    case "$1" in
        clang_64) printf '%s\n' "MacOS" ;;
        gcc_64) printf '%s\n' "Linux" ;;
        *)
            echo "Unknown Qt kit: $1" >&2
            exit 1
            ;;
    esac
}

required_files() {
    case "$1" in
        clang_64)
            printf '%s\n' \
                "bin/qmake" \
                "bin/moc" \
                "bin/uic" \
                "bin/rcc" \
                "bin/macdeployqt" \
                "lib/cmake/Qt5/Qt5Config.cmake" \
                "lib/cmake/Qt5Widgets/Qt5WidgetsConfig.cmake" \
                "lib/QtCore.framework/QtCore" \
                "lib/QtGui.framework/QtGui" \
                "lib/QtWidgets.framework/QtWidgets"
            ;;
        gcc_64)
            printf '%s\n' \
                "bin/qmake" \
                "bin/moc" \
                "bin/uic" \
                "bin/rcc" \
                "lib/cmake/Qt5/Qt5Config.cmake" \
                "lib/cmake/Qt5Widgets/Qt5WidgetsConfig.cmake" \
                "lib/libQt5Core.so" \
                "lib/libQt5Gui.so" \
                "lib/libQt5Widgets.so"
            ;;
    esac
}

find_archive() {
    local archive_dir="$1"
    local platform="$2"
    local module="$3"
    local match

    match="$(find "${archive_dir}" -maxdepth 1 -type f -name "${qt_version}-*${module}-${platform}-*-X86_64.7z" | head -n 1)"
    if [[ -z "${match}" ]]; then
        echo "Missing ${module} archive in ${archive_dir}" >&2
        exit 1
    fi

    printf '%s\n' "${match}"
}

setup_kit() {
    local selected_kit="$1"
    local platform
    local archive_dir
    local target_dir
    local extract_dir
    local source_count

    platform="$(kit_platform "${selected_kit}")"
    archive_dir="${qt_root}/archives/${selected_kit}"
    target_dir="${qt_root}/${qt_version}/${selected_kit}"
    extract_dir="${qt_root}/_extract_${selected_kit}"

    mkdir -p "${archive_dir}" "${target_dir}"

    find "${target_dir}" -maxdepth 1 -type f -name "*.7z" -exec mv -f {} "${archive_dir}/" \;

    qtbase_archive="$(find_archive "${archive_dir}" "${platform}" "qtbase")"
    qtsvg_archive="$(find_archive "${archive_dir}" "${platform}" "qtsvg")"
    qttools_archive="$(find_archive "${archive_dir}" "${platform}" "qttools")"

    assert_in_qt_root "${extract_dir}"
    assert_in_qt_root "${target_dir}"
    rm -rf "${extract_dir}" "${target_dir}"
    mkdir -p "${extract_dir}" "${target_dir}"

    "${sevenzip}" x "${qtbase_archive}" "-o${extract_dir}"
    "${sevenzip}" x "${qtsvg_archive}" "-o${extract_dir}"
    "${sevenzip}" x "${qttools_archive}" "-o${extract_dir}"

    source_count=0
    while IFS= read -r kit_dir; do
        rsync -a "${kit_dir}/" "${target_dir}/"
        source_count=$((source_count + 1))
    done < <(find "${extract_dir}" -type d -path "*/${qt_version}/${selected_kit}" | sort)

    if [[ "${source_count}" -eq 0 ]]; then
        echo "Could not find extracted Qt kit path */${qt_version}/${selected_kit}" >&2
        exit 1
    fi

    mkdir -p "${target_dir}/bin"
    cat > "${target_dir}/bin/qt.conf" <<'EOF'
[Paths]
Prefix=..
EOF

    while IFS= read -r item; do
        if [[ ! -e "${target_dir}/${item}" ]]; then
            echo "Qt kit is missing required item: ${target_dir}/${item}" >&2
            exit 1
        fi
    done < <(required_files "${selected_kit}")

    rm -rf "${extract_dir}"

    echo "${selected_kit} Qt kit is ready: ${target_dir}"
    echo "${selected_kit} archives are stored in: ${archive_dir}"
}

case "${kit}" in
    all)
        setup_kit "clang_64"
        setup_kit "gcc_64"
        ;;
    clang_64|gcc_64)
        setup_kit "${kit}"
        ;;
    *)
        echo "Usage: $0 [auto|clang_64|gcc_64|all]" >&2
        exit 1
        ;;
esac
