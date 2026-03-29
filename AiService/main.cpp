#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <iostream>
#include <string>
#include <thread>
#include <map>
#include <functional>
#include <curl/curl.h>
#include <nlohmann/json.hpp>
#include <fstream>

namespace beast = boost::beast;
namespace http = beast::http;
namespace asio = boost::asio;
using tcp = asio::ip::tcp;
using json = nlohmann::json;

// --- 1. 定义全局配置变量 ---
json global_config;

// libcurl 回调函数
size_t WriteCallback(void* contents, size_t size, size_t nmemb, std::string* s) {
    size_t newLength = size * nmemb;
    s->append((char*)contents, newLength);
    return newLength;
}

// --- 核心：通过 libcurl 访问 AI 接口 ---
std::string call_deepseek_api(const std::string& filename, const std::string& content) {
    CURL* curl = curl_easy_init();
    std::string response_string;

    if(curl) {
        // --- 2. 从全局配置中动态获取 API Key 和 URL ---
        std::string apiKey = global_config["ai_service"]["api_key"].get<std::string>();
        std::string apiUrl = global_config["ai_service"]["api_url"].get<std::string>();

        struct curl_slist* headers = NULL;
        headers = curl_slist_append(headers, "Content-Type: application/json");
        
        // 动态构造 Authorization 头部
        std::string auth_header = "Authorization: Bearer " + apiKey;
        headers = curl_slist_append(headers, auth_header.c_str());

        json ai_payload = {
            {"model", "deepseek-chat"},
            {"messages", {
                {{"role", "system"}, {"content", "你是一个高级档案管理专家。请根据文件名和内容，总结出一个【三层文件夹结构】来存放该文件。格式要求：一级分类/二级分类/三层简述。例如：'工作/财务/薪酬'。只返回路径，不要解释。"}},
                {{"role", "user"}, {"content", "文件名: " + filename + "\n内容摘要: " + content}}
            }},
            {"temperature", 0.3}
        };

        std::string json_str = ai_payload.dump();

        curl_easy_setopt(curl, CURLOPT_URL, apiUrl.c_str());
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, json_str.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_string);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L); // 生产环境建议设为 1L

        CURLcode res = curl_easy_perform(curl);
        curl_easy_cleanup(curl);

        if(res == CURLE_OK) {
            try {
                auto j_res = json::parse(response_string);
                return j_res["choices"][0]["message"]["content"];
            } catch (...) { return "解析失败"; }
        }
    }
    return "AI连接失败";
}

// 处理逻辑
http::response<http::string_body> handle_analyze(const http::request<http::string_body>& req) {
    try {
        auto j = json::parse(req.body());
        std::string filename = j.value("filename", "unknown");
        std::string content = j.value("content", "");

        std::cout << "AiService: Analyzing [" << filename << "]" << std::endl;
        std::string category = call_deepseek_api(filename, content);

        http::response<http::string_body> res{http::status::ok, req.version()};
        res.set(http::field::content_type, "application/json");
        json ret;
        ret["status"] = "success";
        ret["category"] = category;
        res.body() = ret.dump();
        res.prepare_payload();
        return res;
    } catch (...) {
        http::response<http::string_body> res{http::status::bad_request, req.version()};
        res.body() = "Invalid JSON";
        res.prepare_payload();
        return res;
    }
}

std::map<std::string, std::function<http::response<http::string_body>(const http::request<http::string_body>&)>> route_table;

void do_session(tcp::socket socket) {
    beast::error_code ec;
    beast::flat_buffer buffer;
    http::request<http::string_body> req;
    http::read(socket, buffer, req, ec);

    if(!ec) {
        std::string target = req.target().to_string();
        if (route_table.count(target)) {
            auto response = route_table[target](req);
            http::write(socket, response, ec);
        }
    }
    socket.shutdown(tcp::socket::shutdown_send, ec);
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "用法: " << argv[0] << " <config_path>" << std::endl;
        return 1;
    }

    std::ifstream f(argv[1]);
    if (!f.is_open()) {
        std::cerr << "错误: 无法打开配置文件 " << argv[1] << std::endl;
        return 1;
    }

    // --- 3. 加载全局配置 ---
    global_config = json::parse(f);
    
    // 注意：这里要读 ai_service 的端口！
    unsigned short port = global_config["ai_service"]["listen_port"].get<unsigned short>();
    
    route_table["/analyze"] = handle_analyze;

    asio::io_context ioc;
    tcp::acceptor acceptor{ioc, {tcp::v4(), port}};
    std::cout << "AiService started on port " << port << ", using API: " 
              << global_config["ai_service"]["api_url"] << std::endl;

    for(;;) {
        tcp::socket socket{ioc};
        acceptor.accept(socket);
        std::thread(do_session, std::move(socket)).detach();
    }
}