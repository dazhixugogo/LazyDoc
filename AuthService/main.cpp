#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <nlohmann/json.hpp>
#include <mariadb/mysql.h>
#include <iostream>
#include <string>
#include <thread>
#include <map>
#include <fstream>
#include <functional>

namespace beast = boost::beast;
namespace http = beast::http;
namespace asio = boost::asio;
using tcp = asio::ip::tcp;
using json = nlohmann::json;

// --- 1. 定义全局配置变量 ---
json global_config;

using HandlerFunc = std::function<http::response<http::string_body>(const http::request<http::string_body>&)>;

// 通用错误响应函数
http::response<http::string_body> make_error_response(
    const http::request<http::string_body>& req, 
    http::status status, 
    const std::string& error_msg) 
{
    http::response<http::string_body> res{status, req.version()};
    res.set(http::field::content_type, "application/json");
    json j;
    j["status"] = "error";
    j["code"] = static_cast<int>(status);
    j["message"] = error_msg;
    res.body() = j.dump();
    res.prepare_payload();
    return res;
}

// 注册处理函数
http::response<http::string_body> handle_register(const http::request<http::string_body>& req) {
    try {
        auto j = json::parse(req.body());
        std::string user = j.value("username", "");
        std::string pwd = j.value("password", "");

        if (user.empty() || pwd.empty()) 
            return make_error_response(req, http::status::bad_request, "Invalid Input");

        // --- 2. 从全局配置中读取数据库信息 ---
        std::string db_host = global_config["auth_service"]["db_host"].get<std::string>();
        std::string db_user = global_config["auth_service"]["db_user"].get<std::string>();
        std::string db_pass = global_config["auth_service"]["db_pass"].get<std::string>();
        std::string db_name = global_config["auth_service"]["db_name"].get<std::string>();

        MYSQL* conn = mysql_init(NULL);
        // 使用 .c_str() 转换
        if (!mysql_real_connect(conn, db_host.c_str(), db_user.c_str(), db_pass.c_str(), db_name.c_str(), 3306, NULL, 0)) {
            std::string err = mysql_error(conn);
            mysql_close(conn);
            return make_error_response(req, http::status::internal_server_error, "DB Connect Error: " + err);
        }

        std::string sql = "INSERT INTO users (username, password_hash) VALUES ('" + user + "', '" + pwd + "')";
        if (mysql_query(conn, sql.c_str())) {
            std::string err = mysql_error(conn);
            mysql_close(conn);
            return make_error_response(req, http::status::internal_server_error, "SQL Error: " + err);
        }

        mysql_close(conn);
        http::response<http::string_body> res{http::status::ok, req.version()};
        res.set(http::field::content_type, "application/json");
        res.body() = "{\"status\":\"success\",\"message\":\"User registered\"}";
        res.prepare_payload();
        return res;

    } catch (std::exception& e) {
        return make_error_response(req, http::status::bad_request, "Internal Logic Error");
    }
}

// 登录处理函数
http::response<http::string_body> handle_login(const http::request<http::string_body>& req) {
    try {
        auto j = json::parse(req.body());
        std::string user = j.at("username").get<std::string>();
        std::string pwd = j.at("password").get<std::string>();

        // 提取数据库配置
        std::string db_host = global_config["auth_service"]["db_host"].get<std::string>();
        std::string db_user = global_config["auth_service"]["db_user"].get<std::string>();
        std::string db_pass = global_config["auth_service"]["db_pass"].get<std::string>();
        std::string db_name = global_config["auth_service"]["db_name"].get<std::string>();

        MYSQL* conn = mysql_init(NULL);
        if (!mysql_real_connect(conn, db_host.c_str(), db_user.c_str(), db_pass.c_str(), db_name.c_str(), 3306, NULL, 0)) {
            return make_error_response(req, http::status::internal_server_error, "DB Connection Failed");
        }

        std::string sql = "SELECT password_hash FROM users WHERE username = '" + user + "'";
        mysql_query(conn, sql.c_str());
        MYSQL_RES* result = mysql_store_result(conn);
        
        if (result && mysql_num_rows(result) > 0) {
            MYSQL_ROW row = mysql_fetch_row(result);
            std::string db_pwd = row[0];
            mysql_free_result(result);
            mysql_close(conn);

            if (db_pwd == pwd) {
                http::response<http::string_body> res{http::status::ok, req.version()};
                res.set(http::field::content_type, "application/json");
                res.body() = "{\"status\":\"success\", \"message\":\"Login Successful\"}";
                res.prepare_payload();
                return res;
            }
        }
        if(result) mysql_free_result(result);
        mysql_close(conn);
        return make_error_response(req, http::status::unauthorized, "Invalid user or password");

    } catch (...) {
        return make_error_response(req, http::status::bad_request, "Invalid JSON");
    }
}

std::map<std::string, HandlerFunc> route_table;
void init_routes() {
    route_table["/register"] = handle_register;
    route_table["/login"] = handle_login;
}

void do_session(tcp::socket socket) {
    beast::error_code ec;
    beast::flat_buffer buffer;
    http::request<http::string_body> req;
    http::read(socket, buffer, req, ec);

    if(!ec) {
        std::string target = req.target().to_string();
        std::cout << "Request: " << target << std::endl;
        auto it = route_table.find(target);
        if (it != route_table.end()) {
            auto response = it->second(req);
            http::write(socket, response, ec);
        } else {
            http::write(socket, make_error_response(req, http::status::not_found, "Route not found"), ec);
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
        std::cerr << "无法打开配置文件: " << argv[1] << std::endl;
        return 1;
    }

    // --- 3. 将解析出的内容存入全局配置 ---
    global_config = json::parse(f);
    unsigned short port = global_config["auth_service"]["listen_port"].get<unsigned short>(); 

    init_routes();
    
    asio::io_context ioc;
    tcp::acceptor acceptor{ioc, {tcp::v4(), port}};
    std::cout << "AuthService started on port " << port << ", DB Host: " 
              << global_config["auth_service"]["db_host"] << std::endl;

    for(;;) {
        tcp::socket socket{ioc};
        acceptor.accept(socket);
        std::thread(do_session, std::move(socket)).detach();
    }
}