############################################################
# AES-256 加密内核 C仿真脚本

open_project aes256_encrypt_proj
set_top aes256_encrypt

set src_dir "../src/kernel"

add_files "${src_dir}/aes_common.h" -cflags "-I${src_dir}"
add_files "${src_dir}/aes_encrypt.cpp" -cflags "-I${src_dir}"
add_files -tb "${src_dir}/testbench_encrypt.cpp" -cflags "-I${src_dir}"

open_solution "solution1"
set_part "xcu200-fsgd2104-2-e"
create_clock -period 3.33 -name default

csim_design -clean -ldflags "-lcrypto"

exit
