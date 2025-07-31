import xml.etree.ElementTree as ET
import json
import os
import re

def clean_include_path(path):
    """清理包含路径，处理${workspace_loc}和${ProjName}变量"""
    # 处理普通的${workspace_loc://${ProjName}}情况
    path = re.sub(r'\"\$\{workspace_loc://\$\{ProjName\}/', '', path)
    path = re.sub(r'^/', '', path)
    path = re.sub(r'\}\"', '', path)
    path = re.sub(r'\\', '/', path)
    path = re.sub(r'//', '/', path)
    return path

def extract_cproject_info(cproject_path):
    # 解析.cproject文件
    tree = ET.parse(cproject_path)
    root = tree.getroot()

    # 提取头文件路径
    include_paths = []
    include_option = root.find(".//option[@id='ilg.gnuarmeclipse.managedbuild.cross.option.c.compiler.include.paths.634882052']")
    if include_option is not None:
        include_values = include_option.findall("listOptionValue")
        for value in include_values:
            if value.get("builtIn") != "true":  # 排除内置路径
                path = value.get("value")
                if path:
                    print(path)
                    # 清理路径
                    cleaned_path = clean_include_path(path)
                    print(cleaned_path)

                    if cleaned_path:
                        include_paths.append(cleaned_path)
    include_paths = list(set(include_paths))

    # 提取宏定义
    macros = []
    macro_option = root.find(".//option[@id='ilg.gnuarmeclipse.managedbuild.cross.option.cpp.compiler.defs.704468062']")
    if macro_option is not None:
        macro_values = macro_option.findall("listOptionValue")
        for value in macro_values:
            macro = value.get("value")
            if macro:
                macros.append(macro)

    return include_paths, macros

def generate_compile_commands(include_paths, macros, output_file="compile_commands.json"):
    # 获取当前工作目录
    current_dir = os.getcwd()
    
    # 基本编译参数
    base_args = [
        "arm-none-eabi-gcc",
        "-mcpu=cortex-m3",
        "-mthumb",
        "-ffunction-sections",
        "-fdata-sections",
        "-Wall",
        "-O2",
        "-std=gnu11"
    ]

    # 添加宏定义
    for macro in macros:
        base_args.extend(["-D", macro])

    # 添加包含路径
    for path in include_paths:
        # 确保路径是相对路径且不包含变量
        #path = os.path.normpath(path)
        base_args.extend(["-I", path])

    # 添加默认包含路径（根据实际情况可能需要调整）
    default_include = "D:/SoftWare_Work/RT-ThreadStudio/repo/Extract/ToolChain_Support_Packages/ARM/GNU_Tools_for_ARM_Embedded_Processors/5.4.1/arm-none-eabi/include"
    base_args.extend(["-I", default_include])

    # 构建compile_commands.json内容
    compile_commands = [
        {
            "directory": current_dir,
            "arguments": base_args,
            "file": "${file}"
        }
    ]

    # 写入文件
    with open(output_file, "w") as f:
        json.dump(compile_commands, f, indent=4)

if __name__ == "__main__":
    # 配置参数
    cproject_path = ".cproject"  # 修改为你的.cproject文件路径
    
    try:
        # 提取信息并生成compile_commands.json
        include_paths, macros = extract_cproject_info(cproject_path)
        generate_compile_commands(include_paths, macros)
        
        print("compile_commands.json 已生成")
        print(f"包含路径: {include_paths}")
        print(f"宏定义: {macros}")
    except Exception as e:
        print(f"生成compile_commands.json时出错: {str(e)}")