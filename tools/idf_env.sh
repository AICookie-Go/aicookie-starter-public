# Source this file from build scripts after activating ESP-IDF.
# It only checks the environment. Installation is a separate tutorial.
if [[ -z "${IDF_PATH:-}" || ! -f "${IDF_PATH}/tools/idf.py" ]]; then
    echo '缺少有效 IDF_PATH，请先按独立环境教程激活 ESP-IDF 6.0.x。' >&2
    return 1
fi
if [[ -z "${IDF_PYTHON_ENV_PATH:-}" || ! -x "${IDF_PYTHON_ENV_PATH}/bin/python" ]]; then
    echo '缺少 IDF Python 环境，请重新激活所选 ESP-IDF。' >&2
    return 1
fi
IDF_S3="$IDF_PATH"
PY_S3="$IDF_PYTHON_ENV_PATH"
_idf_version="$("$PY_S3/bin/python" "$IDF_S3/tools/idf.py" --version)" || return 1
if [[ ! "$_idf_version" =~ ^ESP-IDF\ v6\.0\.[0-9]+ ]]; then
    echo "需要 ESP-IDF 6.0.x，当前 $_idf_version" >&2
    return 1
fi
if ! command -v xtensa-esp32s3-elf-gcc >/dev/null 2>&1; then
    echo '缺少 S3 编译器，请检查 ESP-IDF 工具环境。' >&2
    return 1
fi
unset _idf_version
