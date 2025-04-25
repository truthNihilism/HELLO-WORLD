#!/bin/bash
# 需确保源代码未被加密前提下进行使用!!!

# 获取当前日期和时间
DATETIME=$(date +"%Y%m%d_%H%M%S")

# 获取当前目录名称
CURRENT_DIR_NAME=$(basename "$PWD")

# 设置 CPPCHECK_REPORT 目录路径
SRC_CC_REPORT="CPPCHECK_REPORT"

# 检查 SRC_CC_REPORT 目录是否存在，如果不存在则创建
if [ ! -d "$SRC_CC_REPORT" ]; then
  mkdir -p "$SRC_CC_REPORT"
fi

# 创建子目录，名称为当前目录名加时间戳
REPORT_SUB_DIR="$SRC_CC_REPORT/${CURRENT_DIR_NAME}_$DATETIME"
mkdir -p "$REPORT_SUB_DIR"

# 设置 cppcheck 的路径和配置
CPPCHECK_PATH="/usr/bin/cppcheck"
SRC_FILELIST="filelist.txt"
OUTPUT_XML="static_analysis_output.xml"

# 自动设置项目标题为当前目录名
CPPCHECK_HTMLREPORT_TITLE="$CURRENT_DIR_NAME"

# 自动查找 cppcheck-htmlreport 工具
CPPCHECK_HTMLREPORT_PATH=$(find /usr /opt -name "cppcheck-htmlreport" 2>/dev/null | head -n 1)

# 如果未找到工具，提示错误并退出
if [ -z "$CPPCHECK_HTMLREPORT_PATH" ]; then
  echo "Error: cppcheck-htmlreport tool not found. Please install it or specify its path."
  exit 1
fi

# 自动生成 filelist.txt
# 查找当前目录及子目录下的所有 C/C++ 文件，写入 filelist.txt
find . -type f \( -name "*.c" -o -name "*.cpp" -o -name "*.h" -o -name "*.hpp" \) > "$SRC_FILELIST"

# 确保 filelist.txt 非空
if [ ! -s "$SRC_FILELIST" ]; then
  echo "Error: No C or C++ source files found in the current directory."
  exit 1
fi

# 执行 cppcheck
#"$CPPCHECK_PATH" --file-list="$SRC_FILELIST" --xml --enable=all 2>"$OUTPUT_XML"
#只保留警告
"$CPPCHECK_PATH" --file-list="$SRC_FILELIST" --xml --enable=warning 2>"$OUTPUT_XML"

# 确认 XML 文件生成成功
if [ -f "$OUTPUT_XML" ]; then
  python3 "$CPPCHECK_HTMLREPORT_PATH" --file="$OUTPUT_XML" \
    --title="$CPPCHECK_HTMLREPORT_TITLE" \
    --report-dir="$REPORT_SUB_DIR" \
    --source-dir="."

  # 删除临时 XML 文件和 filelist.txt
  rm -f "$OUTPUT_XML" "$SRC_FILELIST"
else
  echo "Error: XML output not generated. Check cppcheck execution."
  exit 1
fi

# 打包报告目录为 ZIP 文件
ZIP_FILE="${REPORT_SUB_DIR}.zip"
zip -r "$ZIP_FILE" "$REPORT_SUB_DIR" > /dev/null

if [ $? -eq 0 ]; then
  echo "Report successfully zipped: $ZIP_FILE"
else
  echo "Error: Failed to create ZIP file."
  exit 1
fi

echo "Static analysis completed. Report available in $REPORT_SUB_DIR and $ZIP_FILE."
