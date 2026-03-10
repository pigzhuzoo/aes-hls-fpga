/**
 * AES-256 解密性能测试程序
 * 用于测试FPGA解密内核性能，并与OpenSSL EVP AES-NI对比
 * 支持多种数据大小的测试
 */

#include <iostream>
#include <vector>
#include <cstdlib>
#include <chrono>
#include <numeric>
#include <algorithm>
#include <fstream>
#include <iomanip>
#include "../common/aes_utils.hpp"

struct TestResult {
    std::string size_name;
    int block_count;
    size_t data_size;
    double avg_kernel_ms;
    double min_kernel_ms;
    double max_kernel_ms;
    double avg_h2d_ms;
    double avg_d2h_ms;
    double throughput_gbps;
    double bandwidth_gbps;
    double blocks_per_sec;
    double openssl_time_ms;
    double openssl_throughput_gbps;
    double speedup_kernel;      // OpenSSL / FPGA内核时间
    double speedup_total;       // OpenSSL / FPGA总时间
};

void printUsage(const char* prog_name) {
    std::cout << "使用方法: " << prog_name << " <XCLBIN文件> [选项]" << std::endl;
    std::cout << "选项:" << std::endl;
    std::cout << "  --iterations <N>  设置每种大小的测试批次（默认: 5）" << std::endl;
    std::cout << "  --help, -h        显示帮助信息" << std::endl;
    std::cout << std::endl;
    std::cout << "测试数据大小: 16KB, 64KB, 256KB, 1MB, 4MB, 16MB" << std::endl;
}

void generateHtmlReport(const std::vector<TestResult>& results, const std::string& filename) {
    std::ofstream html(filename);
    html << "<!DOCTYPE html>\n<html>\n<head>\n";
    html << "<meta charset=\"UTF-8\">\n";
    html << "<title>AES-256 FPGA vs OpenSSL 解密性能测试报告</title>\n";
    html << "<script src=\"https://cdn.jsdelivr.net/npm/chart.js\"></script>\n";
    html << "<style>\n";
    html << "body { font-family: 'Segoe UI', Arial, sans-serif; margin: 20px; background-color: #f5f5f5; }\n";
    html << "h1 { color: #333; text-align: center; margin-bottom: 30px; }\n";
    html << "h2 { color: #444; margin-top: 30px; }\n";
    html << ".container { max-width: 1400px; margin: 0 auto; }\n";
    html << "table { border-collapse: collapse; width: 100%; margin: 20px 0; background: white; box-shadow: 0 1px 3px rgba(0,0,0,0.1); }\n";
    html << "th, td { border: 1px solid #ddd; padding: 12px; text-align: center; }\n";
    html << "th { background-color: #2196F3; color: white; font-weight: bold; }\n";
    html << "tr:nth-child(even) { background-color: #f9f9f9; }\n";
    html << "tr:hover { background-color: #f1f1f1; }\n";
    html << ".chart-container { width: 100%; height: 400px; margin: 30px 0; background: white; padding: 20px; box-shadow: 0 1px 3px rgba(0,0,0,0.1); }\n";
    html << ".summary-box { background: white; padding: 20px; margin: 20px 0; border-radius: 5px; box-shadow: 0 1px 3px rgba(0,0,0,0.1); }\n";
    html << ".highlight { color: #2196F3; font-weight: bold; }\n";
    html << ".openssl { color: #FF9800; font-weight: bold; }\n";
    html << ".speedup { color: #FF5722; font-weight: bold; }\n";
    html << ".winner { background-color: #bbdefb; }\n";
    html << "</style>\n</head>\n<body>\n";
    
    html << "<div class=\"container\">\n";
    html << "<h1>AES-256 FPGA vs OpenSSL EVP AES-NI 解密性能对比报告</h1>\n";
    
    html << "<div class=\"summary-box\">\n";
    html << "<h2>测试环境</h2>\n";
    html << "<ul>\n";
    html << "<li>测试平台: Xilinx Alveo U200</li>\n";
    html << "<li>FPGA内核: aes256_decrypt</li>\n";
    html << "<li>CPU: 56 cores, OpenSSL with AES-NI</li>\n";
    html << "<li>测试时间: " << __DATE__ << " " << __TIME__ << "</li>\n";
    html << "</ul>\n";
    html << "</div>\n";
    
    html << "<h2>性能测试结果对比 - 内核执行时间</h2>\n";
    html << "<p>对比FPGA内核执行时间与OpenSSL执行时间（不含数据传输）</p>\n";
    html << "<table>\n";
    html << "<tr>";
    html << "<th>数据大小</th><th>块数</th>";
    html << "<th>FPGA内核(ms)</th><th>FPGA内核吞吐(GB/s)</th>";
    html << "<th>OpenSSL(ms)</th><th>OpenSSL吞吐(GB/s)</th>";
    html << "<th>加速比</th><th>胜出</th>";
    html << "</tr>\n";
    
    for (const auto& r : results) {
        bool fpga_wins_kernel = r.avg_kernel_ms < r.openssl_time_ms;
        html << "<tr" << (fpga_wins_kernel ? " class=\"winner\"" : "") << ">";
        html << "<td>" << r.size_name << "</td>";
        html << "<td>" << r.block_count << "</td>";
        html << "<td>" << std::fixed << std::setprecision(3) << r.avg_kernel_ms << "</td>";
        html << "<td class=\"highlight\">" << std::fixed << std::setprecision(2) << r.throughput_gbps << "</td>";
        html << "<td>" << std::fixed << std::setprecision(3) << r.openssl_time_ms << "</td>";
        html << "<td class=\"openssl\">" << std::fixed << std::setprecision(2) << r.openssl_throughput_gbps << "</td>";
        html << "<td class=\"speedup\">" << std::fixed << std::setprecision(2) << r.speedup_kernel << "x</td>";
        html << "<td>" << (fpga_wins_kernel ? "FPGA" : "OpenSSL") << "</td>";
        html << "</tr>\n";
    }
    html << "</table>\n";
    
    html << "<h2>性能测试结果对比 - 总执行时间</h2>\n";
    html << "<p>对比FPGA总执行时间（含数据传输）与OpenSSL执行时间</p>\n";
    html << "<table>\n";
    html << "<tr>";
    html << "<th>数据大小</th><th>块数</th>";
    html << "<th>FPGA总时间(ms)</th><th>H2D(ms)</th><th>Kernel(ms)</th><th>D2H(ms)</th>";
    html << "<th>OpenSSL(ms)</th>";
    html << "<th>加速比</th><th>胜出</th>";
    html << "</tr>\n";
    
    for (const auto& r : results) {
        double fpga_total = r.avg_h2d_ms + r.avg_kernel_ms + r.avg_d2h_ms;
        bool fpga_wins_total = fpga_total < r.openssl_time_ms;
        html << "<tr" << (fpga_wins_total ? " class=\"winner\"" : "") << ">";
        html << "<td>" << r.size_name << "</td>";
        html << "<td>" << r.block_count << "</td>";
        html << "<td>" << std::fixed << std::setprecision(3) << fpga_total << "</td>";
        html << "<td>" << std::fixed << std::setprecision(3) << r.avg_h2d_ms << "</td>";
        html << "<td>" << std::fixed << std::setprecision(3) << r.avg_kernel_ms << "</td>";
        html << "<td>" << std::fixed << std::setprecision(3) << r.avg_d2h_ms << "</td>";
        html << "<td>" << std::fixed << std::setprecision(3) << r.openssl_time_ms << "</td>";
        html << "<td class=\"speedup\">" << std::fixed << std::setprecision(2) << r.speedup_total << "x</td>";
        html << "<td>" << (fpga_wins_total ? "FPGA" : "OpenSSL") << "</td>";
        html << "</tr>\n";
    }
    html << "</table>\n";
    
    html << "<div class=\"chart-container\"><canvas id=\"throughputChart\"></canvas></div>\n";
    html << "<div class=\"chart-container\"><canvas id=\"timeChart\"></canvas></div>\n";
    html << "<div class=\"chart-container\"><canvas id=\"speedupKernelChart\"></canvas></div>\n";
    html << "<div class=\"chart-container\"><canvas id=\"speedupTotalChart\"></canvas></div>\n";
    html << "<div class=\"chart-container\"><canvas id=\"transferTimeChart\"></canvas></div>\n";
    
    html << "<script>\n";
    
    html << "const labels = [";
    for (size_t i = 0; i < results.size(); i++) {
        if (i > 0) html << ",";
        html << "'" << results[i].size_name << "'";
    }
    html << "];\n";
    
    html << "const fpgaThroughput = [";
    for (size_t i = 0; i < results.size(); i++) {
        if (i > 0) html << ",";
        html << results[i].throughput_gbps;
    }
    html << "];\n";
    
    html << "const opensslThroughput = [";
    for (size_t i = 0; i < results.size(); i++) {
        if (i > 0) html << ",";
        html << results[i].openssl_throughput_gbps;
    }
    html << "];\n";
    
    html << "const fpgaTime = [";
    for (size_t i = 0; i < results.size(); i++) {
        if (i > 0) html << ",";
        html << (results[i].avg_h2d_ms + results[i].avg_kernel_ms + results[i].avg_d2h_ms);
    }
    html << "];\n";
    
    html << "const opensslTime = [";
    for (size_t i = 0; i < results.size(); i++) {
        if (i > 0) html << ",";
        html << results[i].openssl_time_ms;
    }
    html << "];\n";
    
    html << "const speedupKernel = [";
    for (size_t i = 0; i < results.size(); i++) {
        if (i > 0) html << ",";
        html << results[i].speedup_kernel;
    }
    html << "];\n";
    
    html << "const speedupTotal = [";
    for (size_t i = 0; i < results.size(); i++) {
        if (i > 0) html << ",";
        html << results[i].speedup_total;
    }
    html << "];\n";
    
    html << "new Chart(document.getElementById('throughputChart'), {\n";
    html << "  type: 'bar',\n";
    html << "  data: { labels: labels, datasets: [\n";
    html << "    { label: 'FPGA 吞吐量 (GB/s)', data: fpgaThroughput, backgroundColor: 'rgba(33, 150, 243, 0.7)', borderColor: 'rgba(33, 150, 243, 1)', borderWidth: 1 },\n";
    html << "    { label: 'OpenSSL 吞吐量 (GB/s)', data: opensslThroughput, backgroundColor: 'rgba(255, 152, 0, 0.7)', borderColor: 'rgba(255, 152, 0, 1)', borderWidth: 1 }\n";
    html << "  ]},\n";
    html << "  options: { responsive: true, maintainAspectRatio: false, plugins: { title: { display: true, text: 'FPGA vs OpenSSL 吞吐量对比', font: { size: 16 } } }, scales: { y: { beginAtZero: true, title: { display: true, text: 'GB/s' } } } }\n";
    html << "});\n";
    
    html << "new Chart(document.getElementById('timeChart'), {\n";
    html << "  type: 'bar',\n";
    html << "  data: { labels: labels, datasets: [\n";
    html << "    { label: 'FPGA 总时间 (ms)', data: fpgaTime, backgroundColor: 'rgba(33, 150, 243, 0.7)', borderColor: 'rgba(33, 150, 243, 1)', borderWidth: 1 },\n";
    html << "    { label: 'OpenSSL 时间 (ms)', data: opensslTime, backgroundColor: 'rgba(255, 152, 0, 0.7)', borderColor: 'rgba(255, 152, 0, 1)', borderWidth: 1 }\n";
    html << "  ]},\n";
    html << "  options: { responsive: true, maintainAspectRatio: false, plugins: { title: { display: true, text: 'FPGA vs OpenSSL 执行时间对比', font: { size: 16 } } }, scales: { y: { beginAtZero: true, title: { display: true, text: 'ms' } } } }\n";
    html << "});\n";
    
    html << "new Chart(document.getElementById('speedupKernelChart'), {\n";
    html << "  type: 'bar',\n";
    html << "  data: { labels: labels, datasets: [{ label: '内核加速比 (OpenSSL / FPGA内核)', data: speedupKernel, backgroundColor: 'rgba(255, 87, 34, 0.7)', borderColor: 'rgba(255, 87, 34, 1)', borderWidth: 1 }] },\n";
    html << "  options: { responsive: true, maintainAspectRatio: false, plugins: { title: { display: true, text: '内核执行加速比', font: { size: 16 } } }, scales: { y: { beginAtZero: true, title: { display: true, text: '倍' } } } }\n";
    html << "});\n";
    
    html << "new Chart(document.getElementById('speedupTotalChart'), {\n";
    html << "  type: 'bar',\n";
    html << "  data: { labels: labels, datasets: [{ label: '总时间加速比 (OpenSSL / FPGA总时间)', data: speedupTotal, backgroundColor: 'rgba(156, 39, 176, 0.7)', borderColor: 'rgba(156, 39, 176, 1)', borderWidth: 1 }] },\n";
    html << "  options: { responsive: true, maintainAspectRatio: false, plugins: { title: { display: true, text: '总执行时间加速比', font: { size: 16 } } }, scales: { y: { beginAtZero: true, title: { display: true, text: '倍' } } } }\n";
    html << "});\n";
    
    html << "const h2dTime = [";
    for (size_t i = 0; i < results.size(); i++) {
        if (i > 0) html << ",";
        html << results[i].avg_h2d_ms;
    }
    html << "];\n";
    
    html << "const d2hTime = [";
    for (size_t i = 0; i < results.size(); i++) {
        if (i > 0) html << ",";
        html << results[i].avg_d2h_ms;
    }
    html << "];\n";
    
    html << "new Chart(document.getElementById('transferTimeChart'), {\n";
    html << "  type: 'bar',\n";
    html << "  data: { labels: labels, datasets: [\n";
    html << "    { label: 'H2D传输', data: h2dTime, backgroundColor: 'rgba(33, 150, 243, 0.7)', borderColor: 'rgba(33, 150, 243, 1)', borderWidth: 1 },\n";
    html << "    { label: 'D2H传输', data: d2hTime, backgroundColor: 'rgba(156, 39, 176, 0.7)', borderColor: 'rgba(156, 39, 176, 1)', borderWidth: 1 }\n";
    html << "  ]},\n";
    html << "  options: { responsive: true, maintainAspectRatio: false, plugins: { title: { display: true, text: 'FPGA数据传输时间分解', font: { size: 16 } } }, scales: { x: { stacked: false }, y: { beginAtZero: true, title: { display: true, text: 'ms' } } } }\n";
    html << "});\n";
    
    html << "</script>\n";
    html << "</div>\n";
    html << "</body>\n</html>\n";
    html.close();
    
    std::cout << "\nHTML报告已生成: " << filename << std::endl;
}

void generateMarkdownReport(const std::vector<TestResult>& results, const std::string& filename) {
    std::ofstream md(filename);
    md << "# AES-256 FPGA vs OpenSSL EVP AES-NI 解密性能对比报告\n\n";
    
    md << "## 测试环境\n\n";
    md << "- **测试平台**: Xilinx Alveo U200\n";
    md << "- **FPGA内核**: aes256_decrypt\n";
    md << "- **CPU**: 56 cores, OpenSSL with AES-NI\n";
    md << "- **测试时间**: " << __DATE__ << " " << __TIME__ << "\n\n";
    
    md << "## 1. 内核执行时间对比\n\n";
    md << "对比FPGA内核执行时间与OpenSSL执行时间（不含数据传输）\n\n";
    md << "| 数据大小 | 块数 | FPGA内核(ms) | FPGA吞吐(GB/s) | OpenSSL(ms) | OpenSSL吞吐(GB/s) | 加速比 | 胜出 |\n";
    md << "|----------|------|--------------|----------------|-------------|-------------------|--------|------|\n";
    
    for (const auto& r : results) {
        bool fpga_wins_kernel = r.avg_kernel_ms < r.openssl_time_ms;
        md << "| " << r.size_name << " | " << r.block_count << " | "
           << std::fixed << std::setprecision(3) << r.avg_kernel_ms << " | "
           << std::setprecision(2) << r.throughput_gbps << " | "
           << std::setprecision(3) << r.openssl_time_ms << " | "
           << std::setprecision(2) << r.openssl_throughput_gbps << " | "
           << std::setprecision(2) << r.speedup_kernel << "x | "
           << (fpga_wins_kernel ? "FPGA" : "OpenSSL") << " |\n";
    }
    
    md << "\n## 2. 总执行时间对比\n\n";
    md << "对比FPGA总执行时间（含数据传输）与OpenSSL执行时间\n\n";
    md << "| 数据大小 | 块数 | FPGA总时间(ms) | H2D(ms) | Kernel(ms) | D2H(ms) | OpenSSL(ms) | 加速比 | 胜出 |\n";
    md << "|----------|------|----------------|---------|------------|---------|-------------|--------|------|\n";
    
    for (const auto& r : results) {
        double fpga_total = r.avg_h2d_ms + r.avg_kernel_ms + r.avg_d2h_ms;
        bool fpga_wins_total = fpga_total < r.openssl_time_ms;
        md << "| " << r.size_name << " | " << r.block_count << " | "
           << std::fixed << std::setprecision(3) << fpga_total << " | "
           << r.avg_h2d_ms << " | "
           << r.avg_kernel_ms << " | "
           << r.avg_d2h_ms << " | "
           << r.openssl_time_ms << " | "
           << std::setprecision(2) << r.speedup_total << "x | "
           << (fpga_wins_total ? "FPGA" : "OpenSSL") << " |\n";
    }
    
    md << "\n## 性能分析\n\n";
    
    double max_fpga_throughput = 0, max_openssl_throughput = 0;
    std::string max_fpga_size, max_openssl_size;
    for (const auto& r : results) {
        if (r.throughput_gbps > max_fpga_throughput) {
            max_fpga_throughput = r.throughput_gbps;
            max_fpga_size = r.size_name;
        }
        if (r.openssl_throughput_gbps > max_openssl_throughput) {
            max_openssl_throughput = r.openssl_throughput_gbps;
            max_openssl_size = r.size_name;
        }
    }
    
    md << "- **FPGA峰值吞吐量**: " << std::fixed << std::setprecision(2) << max_fpga_throughput << " GB/s (" << max_fpga_size << ")\n";
    md << "- **OpenSSL峰值吞吐量**: " << std::fixed << std::setprecision(2) << max_openssl_throughput << " GB/s (" << max_openssl_size << ")\n";
    md << "- **测试结论**: PCIe传输开销是FPGA的主要瓶颈\n";
    
    md.close();
    std::cout << "Markdown报告已生成: " << filename << std::endl;
}

// 测试OpenSSL性能
double testOpenSSLPerformance(const std::vector<unsigned char>& ciphertext,
                               const std::vector<unsigned char>& key,
                               std::vector<unsigned char>& plaintext,
                               int block_count,
                               int num_iterations) {
    std::vector<double> times;
    
    for (int iter = 0; iter < num_iterations; iter++) {
        auto start = std::chrono::high_resolution_clock::now();
        
        aes256_decrypt_openssl(ciphertext.data(), key.data(), plaintext.data(), block_count);
        
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double, std::milli> duration = end - start;
        times.push_back(duration.count());
    }
    
    return std::accumulate(times.begin(), times.end(), 0.0) / times.size();
}

int main(int argc, char** argv) {
    if (argc < 2) {
        printUsage(argv[0]);
        return EXIT_FAILURE;
    }
    
    std::string binaryFile = argv[1];
    int num_iterations = 5;
    
    for (int i = 2; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--iterations" && i + 1 < argc) {
            num_iterations = std::atoi(argv[++i]);
        } else if (arg == "--help" || arg == "-h") {
            printUsage(argv[0]);
            return EXIT_SUCCESS;
        }
    }
    
    std::vector<int> test_sizes_kb = {16, 64, 256, 1024, 4096, 16384};
    std::vector<std::string> size_names = {"16KB", "64KB", "256KB", "1MB", "4MB", "16MB"};
    
    std::cout << "==========================================" << std::endl;
    std::cout << "AES-256 解密性能测试程序 (FPGA vs OpenSSL)" << std::endl;
    std::cout << "XCLBIN文件: " << binaryFile << std::endl;
    std::cout << "测试批次: " << num_iterations << std::endl;
    std::cout << "测试大小: ";
    for (const auto& name : size_names) std::cout << name << " ";
    std::cout << std::endl;
    std::cout << "==========================================" << std::endl;
    
    try {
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
        
        cl::Kernel kernel_decrypt(program, "aes256_decrypt");
        
        std::vector<TestResult> results;
        
        for (size_t test_idx = 0; test_idx < test_sizes_kb.size(); test_idx++) {
            int size_kb = test_sizes_kb[test_idx];
            int block_count = (size_kb * 1024) / 16;
            size_t data_size = block_count * 16;
            
            std::cout << "\n----------------------------------------" << std::endl;
            std::cout << "测试大小: " << size_names[test_idx] << " (" << block_count << " blocks)" << std::endl;
            std::cout << "----------------------------------------" << std::endl;
            
            std::vector<unsigned char> plaintext, key;
            generate_test_data(plaintext, key, block_count);
            std::vector<unsigned char> ciphertext(data_size);
            std::vector<unsigned char> decrypted(data_size);
            
            // 先用OpenSSL加密生成密文
            aes256_encrypt_openssl(plaintext.data(), key.data(), ciphertext.data(), block_count);
            
            // 测试OpenSSL解密性能
            std::cout << "测试OpenSSL EVP AES-NI解密性能..." << std::endl;
            double openssl_time = testOpenSSLPerformance(ciphertext, key, decrypted, block_count, num_iterations);
            
            // FPGA测试
            cl::Buffer buffer_in(context, CL_MEM_READ_ONLY, data_size);
            cl::Buffer buffer_out(context, CL_MEM_WRITE_ONLY, data_size);
            cl::Buffer buffer_key(context, CL_MEM_READ_ONLY, 32);
            
            kernel_decrypt.setArg(0, buffer_in);
            kernel_decrypt.setArg(1, buffer_out);
            kernel_decrypt.setArg(2, buffer_key);
            kernel_decrypt.setArg(3, block_count);
            
            std::cout << "预热FPGA..." << std::endl;
            queue.enqueueWriteBuffer(buffer_in, CL_FALSE, 0, data_size, ciphertext.data());
            queue.enqueueWriteBuffer(buffer_key, CL_FALSE, 0, 32, key.data());
            queue.enqueueTask(kernel_decrypt);
            queue.finish();
            
            std::cout << "开始FPGA性能测试 (" << num_iterations << "次)..." << std::endl;
            std::vector<double> kernel_times;
            std::vector<double> h2d_times;
            std::vector<double> d2h_times;
            
            for (int iter = 0; iter < num_iterations; iter++) {
                cl::Event h2d_event_in, h2d_event_key, kernel_event, d2h_event;
                
                queue.enqueueWriteBuffer(buffer_in, CL_FALSE, 0, data_size, ciphertext.data(), nullptr, &h2d_event_in);
                queue.enqueueWriteBuffer(buffer_key, CL_FALSE, 0, 32, key.data(), nullptr, &h2d_event_key);
                queue.finish();
                
                cl_ulong h2d_time = getEventDuration(h2d_event_in) + getEventDuration(h2d_event_key);
                h2d_times.push_back(h2d_time / 1e6);
                
                queue.enqueueTask(kernel_decrypt, nullptr, &kernel_event);
                queue.finish();
                
                cl_ulong kernel_time = getEventDuration(kernel_event);
                kernel_times.push_back(kernel_time / 1e6);
                
                queue.enqueueReadBuffer(buffer_out, CL_FALSE, 0, data_size, decrypted.data(), nullptr, &d2h_event);
                queue.finish();
                
                cl_ulong d2h_time = getEventDuration(d2h_event);
                d2h_times.push_back(d2h_time / 1e6);
                
                std::cout << "  批次 " << (iter + 1) << "/" << num_iterations << std::endl;
            }
            
            TestResult result;
            result.size_name = size_names[test_idx];
            result.block_count = block_count;
            result.data_size = data_size;
            
            result.avg_kernel_ms = std::accumulate(kernel_times.begin(), kernel_times.end(), 0.0) / kernel_times.size();
            result.min_kernel_ms = *std::min_element(kernel_times.begin(), kernel_times.end());
            result.max_kernel_ms = *std::max_element(kernel_times.begin(), kernel_times.end());
            result.avg_h2d_ms = std::accumulate(h2d_times.begin(), h2d_times.end(), 0.0) / h2d_times.size();
            result.avg_d2h_ms = std::accumulate(d2h_times.begin(), d2h_times.end(), 0.0) / d2h_times.size();
            
            double total_bytes = block_count * 16.0;
            result.throughput_gbps = (total_bytes / result.avg_kernel_ms) / 1e6;
            
            double total_transfer_bytes = data_size + 32 + data_size;
            result.bandwidth_gbps = (total_transfer_bytes / (result.avg_h2d_ms + result.avg_d2h_ms)) / 1e6;
            
            result.blocks_per_sec = block_count / (result.avg_kernel_ms / 1000.0);
            
            result.openssl_time_ms = openssl_time;
            result.openssl_throughput_gbps = (total_bytes / openssl_time) / 1e6;
            
            double fpga_total = result.avg_h2d_ms + result.avg_kernel_ms + result.avg_d2h_ms;
            result.speedup_kernel = openssl_time / result.avg_kernel_ms;
            result.speedup_total = openssl_time / fpga_total;
            
            results.push_back(result);
            
            std::cout << "\n结果对比:" << std::endl;
            std::cout << "  FPGA:" << std::endl;
            std::cout << "    H2D传输时间: " << std::fixed << std::setprecision(3) << result.avg_h2d_ms << " ms" << std::endl;
            std::cout << "    内核时间: " << std::fixed << std::setprecision(3) << result.avg_kernel_ms << " ms" << std::endl;
            std::cout << "    D2H传输时间: " << std::fixed << std::setprecision(3) << result.avg_d2h_ms << " ms" << std::endl;
            std::cout << "    总时间: " << std::fixed << std::setprecision(3) << fpga_total << " ms" << std::endl;
            std::cout << "    吞吐量: " << std::fixed << std::setprecision(2) << result.throughput_gbps << " GB/s" << std::endl;
            std::cout << "  OpenSSL AES-NI:" << std::endl;
            std::cout << "    时间: " << std::fixed << std::setprecision(3) << result.openssl_time_ms << " ms" << std::endl;
            std::cout << "    吞吐量: " << std::fixed << std::setprecision(2) << result.openssl_throughput_gbps << " GB/s" << std::endl;
            std::cout << "  内核加速比: " << std::fixed << std::setprecision(2) << result.speedup_kernel << "x" << std::endl;
            std::cout << "  总时间加速比: " << std::fixed << std::setprecision(2) << result.speedup_total << "x" << std::endl;
            std::cout << "  内核胜出: " << (result.avg_kernel_ms < openssl_time ? "FPGA" : "OpenSSL") << std::endl;
            std::cout << "  总时间胜出: " << (fpga_total < openssl_time ? "FPGA" : "OpenSSL") << std::endl;
        }
        
        std::cout << "\n==========================================" << std::endl;
        std::cout << "        性能测试总结" << std::endl;
        std::cout << "==========================================" << std::endl;
        
        std::cout << "\n## 1. 内核执行时间对比" << std::endl;
        std::cout << "\n| 数据大小 | FPGA内核 | OpenSSL | FPGA吞吐 | OpenSSL吞吐 | 加速比 | 胜出 |" << std::endl;
        std::cout << "|----------|----------|---------|----------|-------------|--------|------|" << std::endl;
        for (const auto& r : results) {
            std::cout << "| " << r.size_name << " | " << std::fixed << std::setprecision(3) << r.avg_kernel_ms 
                      << " ms | " << r.openssl_time_ms << " ms | " << std::setprecision(2) << r.throughput_gbps 
                      << " GB/s | " << r.openssl_throughput_gbps << " GB/s | " << r.speedup_kernel << "x | " 
                      << (r.avg_kernel_ms < r.openssl_time_ms ? "FPGA" : "OpenSSL") << " |" << std::endl;
        }
        
        std::cout << "\n## 2. 总执行时间对比" << std::endl;
        std::cout << "\n| 数据大小 | FPGA总时间 | H2D | Kernel | D2H | OpenSSL | 加速比 | 胜出 |" << std::endl;
        std::cout << "|----------|------------|-----|--------|-----|---------|--------|------|" << std::endl;
        for (const auto& r : results) {
            double fpga_total = r.avg_h2d_ms + r.avg_kernel_ms + r.avg_d2h_ms;
            std::cout << "| " << r.size_name << " | " << std::fixed << std::setprecision(3) << fpga_total 
                      << " ms | " << r.avg_h2d_ms << " ms | " << r.avg_kernel_ms << " ms | " << r.avg_d2h_ms 
                      << " ms | " << r.openssl_time_ms << " ms | " << r.speedup_total << "x | " 
                      << (fpga_total < r.openssl_time_ms ? "FPGA" : "OpenSSL") << " |" << std::endl;
        }
        
        generateHtmlReport(results, "../reports/performance_report_decrypt.html");
        generateMarkdownReport(results, "../reports/performance_report_decrypt.md");
        
        std::cout << "\n==========================================" << std::endl;
        std::cout << "所有测试完成！" << std::endl;
        std::cout << "==========================================" << std::endl;
        
        return EXIT_SUCCESS;
        
    } catch (const std::exception& e) {
        std::cerr << "错误: " << e.what() << std::endl;
        return EXIT_FAILURE;
    }
    
    return EXIT_SUCCESS;
}
