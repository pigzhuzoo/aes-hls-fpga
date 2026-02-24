# 导出Vitis HLS IP脚本
# 将HLS综合结果打包为IP，供Vitis v++使用
set project_name "aes_hls_project"
set top_func "aes256_hls"
set solution_name "solution1"

open_project ${project_name}
open_solution ${solution_name}

# 导出IP核（XO格式）
puts "INFO: Exporting IP as XO file..."
export_design -format ip_catalog -rtl verilog

close_project
exit
