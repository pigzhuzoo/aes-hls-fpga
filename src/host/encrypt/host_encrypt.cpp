/**
 * AES-256 加密主机程序
 * 用于控制FPGA加密内核执行
 */

#include <iostream>
#include <vector>
#include <cstdlib>
#include <chrono>
#include <numeric>
#include "../common/aes_utils.hpp"

void printUsage(const char* prog_name) {
    std::cout << "使用方法: " << prog_name << " <XCLBIN文件> [选项]" << std::endl;
    std::cout << "选项:" << std::endl;
    std::cout << "  --blocks <N>      设置数据块数（默认: 1024）" << std::endl;
    std::cout << "  --iterations <N>  设置测试批次（默认: 1）" << std::endl;
    std::cout << "  --help, -h        显示帮助信息" << std::endl;
    std::cout << std::endl;
    std::cout << "示例:" << std::endl;
    std::cout << "  " << prog_name << " aes.xclbin" << std::endl;
    std::cout << "  " << prog_name << " aes.xclbin --blocks 4096 --iterations 10" << std::endl;
}

PerformanceStats runEncryptKernel(cl::CommandQueue& queue, cl::Kernel& kernel,
                                   cl::Buffer& buffer_in, cl::Buffer& buffer_out, cl::Buffer& buffer_key,
                                   std::vector<unsigned char>& plaintext, std::vector<unsigned char>& key,
                                   std::vector<unsigned char>& ciphertext,
                                   int block_count, size_t data_size) {
    PerformanceStats stats;
    cl::Event h2d_event_in, h2d_event_key, kernel_event, d2h_event;
    
    queue.enqueueWriteBuffer(buffer_in, CL_FALSE, 0, data_size, plaintext.data(), nullptr, &h2d_event_in);
    queue.enqueueWriteBuffer(buffer_key, CL_FALSE, 0, 32, key.data(), nullptr, &h2d_event_key);
    queue.finish();
    
    cl_ulong h2d_time = getEventDuration(h2d_event_in) + getEventDuration(h2d_event_key);
    stats.h2d_time_ms = h2d_time / 1e6;
    
    queue.enqueueTask(kernel, nullptr, &kernel_event);
    queue.finish();
    
    cl_ulong kernel_time = getEventDuration(kernel_event);
    stats.kernel_time_ms = kernel_time / 1e6;
    
    queue.enqueueReadBuffer(buffer_out, CL_FALSE, 0, data_size, ciphertext.data(), nullptr, &d2h_event);
    queue.finish();
    
    cl_ulong d2h_time = getEventDuration(d2h_event);
    stats.d2h_time_ms = d2h_time / 1e6;
    
    stats.total_time_ms = stats.h2d_time_ms + stats.kernel_time_ms + stats.d2h_time_ms;
    
    double total_bits = block_count * 128.0;
    stats.throughput_gbps = (total_bits / stats.kernel_time_ms) / 1e6;
    
    double total_bytes = data_size + 32 + data_size;
    stats.bandwidth_gbps = (total_bytes / (stats.h2d_time_ms + stats.d2h_time_ms)) / 1e6;
    
    stats.blocks_per_sec = block_count / (stats.kernel_time_ms / 1000.0);
    
    return stats;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        printUsage(argv[0]);
        return EXIT_FAILURE;
    }
    
    std::string binaryFile = argv[1];
    int block_count = 1024;
    int num_iterations = 1;
    
    for (int i = 2; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--blocks" && i + 1 < argc) {
            block_count = std::atoi(argv[++i]);
        } else if (arg == "--iterations" && i + 1 < argc) {
            num_iterations = std::atoi(argv[++i]);
        } else if (arg == "--help" || arg == "-h") {
            printUsage(argv[0]);
            return EXIT_SUCCESS;
        }
    }
    
    size_t data_size = block_count * 16;
    
    std::cout << "==========================================" << std::endl;
    std::cout << "AES-256 加密主机程序" << std::endl;
    std::cout << "XCLBIN文件: " << binaryFile << std::endl;
    std::cout << "数据块数: " << block_count << std::endl;
    std::cout << "总数据量: " << data_size << " 字节 (" << (data_size / 1024.0 / 1024.0) << " MB)" << std::endl;
    std::cout << "测试批次: " << num_iterations << std::endl;
    std::cout << "==========================================" << std::endl;
    
    try {
        std::vector<unsigned char> plaintext, key;
        generate_test_data(plaintext, key, block_count);
        
        std::vector<unsigned char> ciphertext(data_size);
        std::vector<unsigned char> expected_ciphertext(data_size);
        
        std::cout << "\n生成OpenSSL参考加密结果..." << std::endl;
        aes256_encrypt_openssl(plaintext.data(), key.data(), expected_ciphertext.data(), block_count);
        std::cout << "参考加密结果生成完成。" << std::endl;
        
        cl::Context context;
        cl::CommandQueue queue;
        cl::Program program;
        
        auto devices = xcl::get_xil_devices();
        auto device = devices[0];
        
        context = cl::Context(device);
        queue = cl::CommandQueue(context, device, CL_QUEUE_PROFILING_ENABLE);
        
        auto fileBuf = xcl::read_binary_file(binaryFile);
        cl::Program::Binaries bins;
        bins.push_back({fileBuf.data(), fileBuf.size()});
        devices.resize(1);
        program = cl::Program(context, devices, bins);
        
        cl::Kernel kernel_encrypt(program, "aes256_encrypt");
        
        cl::Buffer buffer_in(context, CL_MEM_READ_ONLY, data_size);
        cl::Buffer buffer_out(context, CL_MEM_WRITE_ONLY, data_size);
        cl::Buffer buffer_key(context, CL_MEM_READ_ONLY, 32);
        
        kernel_encrypt.setArg(0, buffer_in);
        kernel_encrypt.setArg(1, buffer_out);
        kernel_encrypt.setArg(2, buffer_key);
        kernel_encrypt.setArg(3, block_count);
        
        bool encrypt_passed = true;
        std::vector<PerformanceStats> encrypt_stats_list;
        
        for (int iter = 0; iter < num_iterations; iter++) {
            if (num_iterations > 1) {
                std::cout << "\n--- 加密测试批次 " << (iter + 1) << "/" << num_iterations << " ---" << std::endl;
            }
            
            PerformanceStats stats = runEncryptKernel(queue, kernel_encrypt, 
                                                       buffer_in, buffer_out, buffer_key,
                                                       plaintext, key, ciphertext, 
                                                       block_count, data_size);
            encrypt_stats_list.push_back(stats);
            
            if (num_iterations == 1) {
                printPerformanceReport(stats, block_count, data_size, "加密");
            }
            
            if (iter == 0) {
                encrypt_passed = verify_result(ciphertext, expected_ciphertext, block_count, "加密");
            }
        }
        
        if (num_iterations > 1) {
            std::cout << "\n==========================================" << std::endl;
            std::cout << "        加密平均性能报告（" << num_iterations << "次测试）" << std::endl;
            
            PerformanceStats avg = {0, 0, 0, 0, 0, 0, 0};
            for (const auto& s : encrypt_stats_list) {
                avg.kernel_time_ms += s.kernel_time_ms;
                avg.h2d_time_ms += s.h2d_time_ms;
                avg.d2h_time_ms += s.d2h_time_ms;
                avg.total_time_ms += s.total_time_ms;
                avg.throughput_gbps += s.throughput_gbps;
                avg.bandwidth_gbps += s.bandwidth_gbps;
                avg.blocks_per_sec += s.blocks_per_sec;
            }
            int n = encrypt_stats_list.size();
            avg.kernel_time_ms /= n;
            avg.h2d_time_ms /= n;
            avg.d2h_time_ms /= n;
            avg.total_time_ms /= n;
            avg.throughput_gbps /= n;
            avg.bandwidth_gbps /= n;
            avg.blocks_per_sec /= n;
            
            printPerformanceReport(avg, block_count, data_size, "加密");
        }
        
        std::cout << "\n==========================================" << std::endl;
        std::cout << "测试总结" << std::endl;
        std::cout << "==========================================" << std::endl;
        std::cout << (encrypt_passed ? "✓ 加密验证通过" : "✗ 加密验证失败") << std::endl;
        std::cout << "==========================================" << std::endl;
        
        return encrypt_passed ? EXIT_SUCCESS : EXIT_FAILURE;
        
    } catch (const std::exception& e) {
        std::cerr << "错误: " << e.what() << std::endl;
        return EXIT_FAILURE;
    }
    
    return EXIT_SUCCESS;
}
