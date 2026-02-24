#include <iostream>
#include <iomanip>
#include <vector>
#include <string>
#include <fstream>
#include <cmath>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <numeric>
#include "xcl2.hpp"

#include <openssl/evp.h>

using namespace std;

struct PerformanceStats {
    double h2d_time_ms;
    double kernel_time_ms;
    double d2h_time_ms;
    double total_time_ms;
    double throughput_gbps;
    double bandwidth_gbps;
    double blocks_per_sec;
};

void aes256_encrypt_openssl(const unsigned char* plaintext,
                           const unsigned char* key,
                           unsigned char* ciphertext,
                           int block_count) {
    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (!ctx) {
        cerr << "Failed to create EVP context" << endl;
        return;
    }
    
    unsigned char iv[16] = {0};
    int len;
    
    EVP_EncryptInit_ex(ctx, EVP_aes_256_ecb(), nullptr, key, iv);
    EVP_CIPHER_CTX_set_padding(ctx, 0);
    
    EVP_EncryptUpdate(ctx, ciphertext, &len, plaintext, block_count * 16);
    EVP_EncryptFinal_ex(ctx, ciphertext + len, &len);
    
    EVP_CIPHER_CTX_free(ctx);
}

cl_ulong getEventDuration(cl::Event& event) {
    cl_ulong start, end;
    event.getProfilingInfo(CL_PROFILING_COMMAND_START, &start);
    event.getProfilingInfo(CL_PROFILING_COMMAND_END, &end);
    return end - start;
}

PerformanceStats runTest(cl::CommandQueue& queue, cl::Kernel& kernel,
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
    
    double total_bytes = block_count * 16.0;
    stats.throughput_gbps = (total_bytes / stats.kernel_time_ms) / 1e6;
    
    double total_transfer_bytes = data_size + 32 + data_size;
    stats.bandwidth_gbps = (total_transfer_bytes / (stats.h2d_time_ms + stats.d2h_time_ms)) / 1e6;
    
    stats.blocks_per_sec = block_count / (stats.kernel_time_ms / 1000.0);
    
    return stats;
}

void generate_html_report(const std::vector<std::string>& sizes,
                          const std::vector<PerformanceStats>& stats,
                          const std::string& filename) {
    ofstream html(filename);
    html << "<!DOCTYPE html>\n<html>\n<head>\n";
    html << "<title>AES-256 FPGA Performance Report</title>\n";
    html << "<script src=\"https://cdn.jsdelivr.net/npm/chart.js@4.4.0/dist/chart.umd.min.js\"></script>\n";
    html << "<style>";
    html << "body { font-family: Arial, sans-serif; margin: 20px; background-color: #f5f5f5; }";
    html << "h1 { color: #333; text-align: center; }";
    html << "table { border-collapse: collapse; width: 90%; margin: 20px auto; }";
    html << "th, td { border: 1px solid #ddd; padding: 12px; text-align: right; }";
    html << "th { background-color: #4CAF50; color: white; }";
    html << "tr:nth-child(even) { background-color: #f2f2f2; }";
    html << ".chart-container { width: 80%; margin: 30px auto; }";
    html << "</style></head><body>\n";
    html << "<h1>AES-256 FPGA Performance Report (4-Engine Parallel)</h1>\n";
    
    html << "<table>\n<tr>";
    html << "<th>Data Size</th><th>H2D (ms)</th><th>Kernel (ms)</th><th>D2H (ms)</th><th>Total (ms)</th>";
    html << "<th>Throughput (GB/s)</th><th>Bandwidth (GB/s)</th><th>Blocks/sec</th>";
    html << "</tr>\n";
    
    for (size_t i = 0; i < sizes.size(); i++) {
        html << "<tr>";
        html << "<td>" << sizes[i] << "</td>";
        html << "<td>" << fixed << setprecision(3) << stats[i].h2d_time_ms << "</td>";
        html << "<td>" << fixed << setprecision(3) << stats[i].kernel_time_ms << "</td>";
        html << "<td>" << fixed << setprecision(3) << stats[i].d2h_time_ms << "</td>";
        html << "<td>" << fixed << setprecision(3) << stats[i].total_time_ms << "</td>";
        html << "<td>" << fixed << setprecision(2) << stats[i].throughput_gbps << "</td>";
        html << "<td>" << fixed << setprecision(2) << stats[i].bandwidth_gbps << "</td>";
        html << "<td>" << fixed << setprecision(0) << stats[i].blocks_per_sec << "</td>";
        html << "</tr>\n";
    }
    html << "</table>\n";
    
    html << "<div class=\"chart-container\"><canvas id=\"throughputChart\"></canvas></div>\n";
    html << "<div class=\"chart-container\"><canvas id=\"latencyChart\"></canvas></div>\n";
    html << "<div class=\"chart-container\"><canvas id=\"blocksChart\"></canvas></div>\n";
    
    html << "<script>\n";
    html << "const sizes = " << "[";
    for (size_t i = 0; i < sizes.size(); i++) {
        if (i > 0) html << ",";
        html << "'" << sizes[i] << "'";
    }
    html << "];\n";
    
    html << "const throughput = " << "[";
    for (size_t i = 0; i < stats.size(); i++) {
        if (i > 0) html << ",";
        html << stats[i].throughput_gbps;
    }
    html << "];\n";
    
    html << "const kernelTime = " << "[";
    for (size_t i = 0; i < stats.size(); i++) {
        if (i > 0) html << ",";
        html << stats[i].kernel_time_ms;
    }
    html << "];\n";
    
    html << "const blocksPerSec = " << "[";
    for (size_t i = 0; i < stats.size(); i++) {
        if (i > 0) html << ",";
        html << stats[i].blocks_per_sec;
    }
    html << "];\n";
    
    html << "new Chart(document.getElementById('throughputChart'), {\n";
    html << "  type: 'line', data: { labels: sizes, datasets: [{\n";
    html << "    label: 'Throughput (GB/s)', data: throughput, borderColor: 'rgb(75, 192, 192)',\n";
    html << "    backgroundColor: 'rgba(75, 192, 192, 0.2)', tension: 0.3, fill: true\n";
    html << "  }] }, options: { responsive: true, plugins: { title: { display: true, text: 'AES-256 Throughput vs Data Size' } },\n";
    html << "    scales: { y: { beginAtZero: true, title: { display: true, text: 'GB/s' } } }\n";
    html << "  }\n});\n";
    
    html << "new Chart(document.getElementById('latencyChart'), {\n";
    html << "  type: 'line', data: { labels: sizes, datasets: [{\n";
    html << "    label: 'Kernel Time (ms)', data: kernelTime, borderColor: 'rgb(255, 99, 132)',\n";
    html << "    backgroundColor: 'rgba(255, 99, 132, 0.2)', tension: 0.3, fill: true\n";
    html << "  }] }, options: { responsive: true, plugins: { title: { display: true, text: 'Kernel Execution Time vs Data Size' } },\n";
    html << "    scales: { y: { beginAtZero: true, title: { display: true, text: 'ms' } } }\n";
    html << "  }\n});\n";
    
    html << "new Chart(document.getElementById('blocksChart'), {\n";
    html << "  type: 'line', data: { labels: sizes, datasets: [{\n";
    html << "    label: 'Blocks/sec', data: blocksPerSec, borderColor: 'rgb(75, 192, 192)',\n";
    html << "    backgroundColor: 'rgba(75, 192, 192, 0.2)', tension: 0.3, fill: true\n";
    html << "  }] }, options: { responsive: true, plugins: { title: { display: true, text: 'Block Processing Speed vs Data Size' } },\n";
    html << "    scales: { y: { beginAtZero: true, title: { display: true, text: 'Blocks/sec' } } }\n";
    html << "  }\n});\n";
    
    html << "</script>\n</body>\n</html>\n";
    html.close();
    
    cout << "HTML报告已生成: " << filename << endl;
}

int main(int argc, char** argv) {
    srand(0x12345678);
    
    if (argc != 2) {
        cerr << "Usage: " << argv[0] << " <xclbin_file>" << endl;
        return EXIT_FAILURE;
    }
    
    std::string binaryFile = argv[1];
    
    cout << "==========================================" << endl;
    cout << "AES-256 FPGA 性能测试 (4-Engine Parallel)" << endl;
    cout << "XCLBIN文件: " << binaryFile << endl;
    cout << "==========================================" << endl;
    
    vector<int> block_counts = {
        4 * 1024 / 16,
        16 * 1024 / 16,
        64 * 1024 / 16,
        256 * 1024 / 16,
        1024 * 1024 / 16,
        4 * 1024 * 1024 / 16,
        16 * 1024 * 1024 / 16
    };
    
    vector<string> size_names = {"4KB", "16KB", "64KB", "256KB", "1MB", "4MB", "16MB"};
    vector<PerformanceStats> all_stats;
    
    try {
        vector<unsigned char> key;
        key.resize(32);
        for (int i = 0; i < 32; i++) {
            key[i] = rand() & 0xFF;
        }
        
        auto devices = xcl::get_xil_devices();
        auto device = devices[0];
        
        cl::Context context(device);
        cl::CommandQueue queue(context, device, CL_QUEUE_PROFILING_ENABLE);
        
        auto fileBuf = xcl::read_binary_file(binaryFile);
        cl::Program::Binaries bins;
        bins.push_back({fileBuf.data(), fileBuf.size()});
        devices.resize(1);
        cl::Program program(context, devices, bins);
        cl::Kernel kernel(program, "aes256_hls");
        
        for (size_t test_idx = 0; test_idx < block_counts.size(); test_idx++) {
            int block_count = block_counts[test_idx];
            size_t data_size = block_count * 16;
            
            cout << "\n测试数据大小: " << size_names[test_idx] << " (" << block_count << " blocks, " << data_size << " bytes)" << endl;
            
            vector<unsigned char> plaintext, ciphertext, ref_ciphertext;
            plaintext.resize(data_size);
            ciphertext.resize(data_size);
            ref_ciphertext.resize(data_size);
            
            for (int i = 0; i < data_size; i++) {
                plaintext[i] = rand() & 0xFF;
            }
            
            aes256_encrypt_openssl(plaintext.data(), key.data(), ref_ciphertext.data(), block_count);
            
            cl::Buffer buffer_in(context, CL_MEM_READ_ONLY, data_size);
            cl::Buffer buffer_out(context, CL_MEM_WRITE_ONLY, data_size);
            cl::Buffer buffer_key(context, CL_MEM_READ_ONLY, 32);
            
            kernel.setArg(0, buffer_in);
            kernel.setArg(1, buffer_out);
            kernel.setArg(2, buffer_key);
            kernel.setArg(3, block_count);
            
            PerformanceStats stats = runTest(queue, kernel, buffer_in, buffer_out, buffer_key,
                                             plaintext, key, ciphertext, block_count, data_size);
            
            all_stats.push_back(stats);
            
            bool verify_ok = true;
            for (int i = 0; i < data_size; i++) {
                if (ciphertext[i] != ref_ciphertext[i]) {
                    verify_ok = false;
                    break;
                }
            }
            
            cout << "  H2D时间: " << fixed << setprecision(3) << stats.h2d_time_ms << " ms" << endl;
            cout << "  Kernel时间: " << fixed << setprecision(3) << stats.kernel_time_ms << " ms" << endl;
            cout << "  D2H时间: " << fixed << setprecision(3) << stats.d2h_time_ms << " ms" << endl;
            cout << "  吞吐量: " << fixed << setprecision(2) << stats.throughput_gbps << " GB/s" << endl;
            cout << "  内存带宽: " << fixed << setprecision(2) << stats.bandwidth_gbps << " GB/s" << endl;
            cout << "  数据块处理速度: " << fixed << setprecision(0) << stats.blocks_per_sec << " blocks/sec" << endl;
            cout << "  验证: " << (verify_ok ? "✓ 通过" : "✗ 失败") << endl;
        }
        
        generate_html_report(size_names, all_stats, "../reports/performance_report.html");
        
        cout << "\n==========================================" << endl;
        cout << "所有测试完成！" << endl;
        cout << "报告已生成: performance_report.html" << endl;
        cout << "==========================================" << endl;
        
    } catch (const std::exception& err) {
        cout << "ERROR: " << err.what() << endl;
        return EXIT_FAILURE;
    }
    
    return EXIT_SUCCESS;
}
