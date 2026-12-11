#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
用于从 MFC 调用的脚本：处理 .asc 文件并保存结果图片。
用法: python process_asc_file.py <asc_file_path>
"""

import sys
import os

# 添加当前目录到路径，以便导入 main 模块
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from main import run_pipeline


def main():
    if len(sys.argv) < 2:
        print("ERROR: Missing ASC file path argument", file=sys.stderr)
        sys.exit(1)
    
    asc_path = sys.argv[1]
    
    # 检查文件是否存在
    if not os.path.exists(asc_path):
        print(f"ERROR: File not found: {asc_path}", file=sys.stderr)
        sys.exit(1)
    
    if not asc_path.lower().endswith('.asc'):
        print(f"ERROR: File is not a .asc file: {asc_path}", file=sys.stderr)
        sys.exit(1)
    
    # 确定输出目录：.asc 文件同目录下的 bs_output 文件夹
    asc_dir = os.path.dirname(os.path.abspath(asc_path))
    output_dir = os.path.join(asc_dir, "bs_output")
    
    try:
        # 运行处理流程
        result = run_pipeline(
            asc_path,
            hot_n=3.0,
            blur_sigma=1.2,
            peak_ratio=0.5,
            dr=5,
            thr_n=3.0,
            output_dir=output_dir
        )
        
        print(f"SUCCESS: Processed {asc_path}")
        print(f"Output directory: {output_dir}")
        print(f"Center: {result['center']}")
        sys.exit(0)
        
    except Exception as e:
        print(f"ERROR: {str(e)}", file=sys.stderr)
        import traceback
        traceback.print_exc(file=sys.stderr)
        sys.exit(1)


if __name__ == "__main__":
    main()
