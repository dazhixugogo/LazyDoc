#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <iostream>
#include <string>
#include <thread>
#include <map>
#include <fstream>
#include <nlohmann/json.hpp>
namespace beast = boost::beast;
namespace http = beast::http;
namespace asio = boost::asio;
using tcp = asio::ip::tcp;
using json = nlohmann::json;
// --- 路由配置表：路径 -> 目标端口 ---
// 这样改的好处是：以后增加新服务，只需在这里加一行，不用动核心逻辑
std::map<std::string, std::string> routing_table;
// --- 通用转发函数：将请求转发给指定的端口 ---
http::response<http::string_body> forward_to_backend(http::request<http::string_body> client_req, const std::string& target_addr) {
    size_t colon_pos = target_addr.find(':');
    std::string target_host = target_addr.substr(0, colon_pos);
    std::string target_port = target_addr.substr(colon_pos + 1);
    try {
        asio::io_context ioc;
        tcp::resolver resolver{ioc};
        beast::tcp_stream stream{ioc};
        
        // 1. 根据传入的端口进行连接
        auto const results = resolver.resolve(target_host, target_port);
        stream.connect(results);

        // 2. 准备转发请求
        client_req.set(http::field::host, target_host + target_port);

        // 3. 发送给后端服务
        http::write(stream, client_req);

        // 4. 读取后端返回的结果
        beast::flat_buffer buffer;
        http::response<http::string_body> res;
        http::read(stream, buffer, res);

        // 5. 关闭连接并返回结果
        beast::error_code ec;
        stream.socket().shutdown(tcp::socket::shutdown_both, ec);
        return res;

    } catch (std::exception const& e) {
        // 后端服务没开
        http::response<http::string_body> error_res{http::status::bad_gateway, client_req.version()};
        error_res.set(http::field::content_type, "application/json");
        error_res.body() = "{\"error\": \"Service on port " + target_port + " is unreachable\"}";
        error_res.prepare_payload();
        return error_res;
    }
}

// 处理客户端连接的会话
void do_session(tcp::socket socket) {
    beast::error_code ec;
    beast::flat_buffer buffer;
    
    // 1. 读取客户端发给网关的请求
    http::request<http::string_body> req;
    http::read(socket, buffer, req, ec);

    if(!ec) {
        std::string target = req.target().to_string(); // 获取请求路径
        std::cout << "Gateway: Incoming request for " << target << std::endl;

        // 2. --- 核心改动：在 Map 中寻找目标端口 ---
        auto it = routing_table.find(target);
        
        if (it != routing_table.end()) {
            std::string port = it->second;
            std::cout << "Gateway: Routing " << target << " to localhost:" << port << std::endl;
            
            // 执行转发逻辑
            auto backend_res = forward_to_backend(req, port);
            
            // 3. 将后端的结果还给客户端
            http::write(socket, backend_res, ec);
        } else {
            // 没在 Map 里找到路由
            http::response<http::string_body> res{http::status::not_found, req.version()};
            res.body() = "Gateway: Route not defined in routing table";
            res.prepare_payload();
            http::write(socket, res, ec);
        }
    }
    socket.shutdown(tcp::socket::shutdown_send, ec);
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "用法: " << argv[0] << " <config_path>" << std::endl;
        std::cerr << "示例: ./Gateway ../../config.json" << std::endl;
        return 1;
    }

    std::string configPath = argv[1];
    std::ifstream f(configPath);
    if (!f.is_open()) {
        std::cerr << "错误: 无法打开配置文件 " << configPath << std::endl;
        return 1;
    }

    json config = json::parse(f);
    try {
        // 2. 从 JSON 对象中提取后端服务的地址
        // 假设你的 JSON 结构是 {"gateway": {"auth_service_addr": "127.0.0.1:8081", ...}}
        std::string authAddr = config["gateway"]["auth_service_addr"];
        std::string aiAddr   = config["gateway"]["ai_service_addr"];

        // 3. 动态填充路由表
        // 注意：这里我们将路径映射到完整的 "IP:端口" 字符串
        routing_table["/register"] = authAddr;
        routing_table["/login"]    = authAddr;
        routing_table["/analyze"]  = aiAddr;

        std::cout << "--- 路由表初始化完成 ---" << std::endl;
        std::cout << "[Auth] -> " << authAddr << std::endl;
        std::cout << "[AI  ] -> " << aiAddr << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "配置解析错误: " << e.what() << std::endl;
        return 1;
    }
    try {
        asio::io_context ioc;
        tcp::acceptor acceptor{ioc, {tcp::v4(), 8080}}; // 网关监听 8080
        std::cout << "Dynamic Gateway Server (Beast) started at 0.0.0.0:8080" << std::endl;

        for(;;) {
            tcp::socket socket{ioc};
            acceptor.accept(socket);
            std::thread(do_session, std::move(socket)).detach();
        }
    } catch (std::exception const& e) {
        std::cerr << "Main Error: " << e.what() << std::endl;
    }
}