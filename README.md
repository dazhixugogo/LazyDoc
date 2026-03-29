# 懒人文档 (LazyDoc) - AI 驱动的分布式自动化归档系统

LazyDoc 是一款基于 C++ 开发的高性能办公自动化工具。它能实时监控指定文件夹，利用大模型（LLM）对文件内容进行语义分析，并自动建立三层结构的目录进行归档。

## 🌟 核心特性
- **微服务架构**：基于 Boost.Beast 实现 Gateway、Auth、AI 三大服务解耦。
- **AI 智能分类**：接入 DeepSeek API，实现语义级的“总结并分类”。
- **指纹校验**：引入 MD5 校验机制，完美解决文件保存时的重复触发问题。
- **跨平台联调**：Linux 服务端 + Windows Qt 客户端的工业级链路。

## 🛠️ 技术栈
- **前端**：Qt 6 (C++), QNetworkAccessManager, QFileSystemWatcher
- **后端**：C++20, Boost.Asio, Boost.Beast, libcurl
- **数据库**：MySQL 8.0 / MariaDB
- **模型**：DeepSeek-V3 API

## 🚀 快速开始
1. **数据库**：导入 `database/init.sql`，开启远程访问。
2. **服务端 (Ubuntu)**：
   - 运行 `sudo ./setup.sh` 安装依赖。
   - 编译：`mkdir build && cd build && cmake .. && make`
   - 启动：`./Gateway ../../config.json`
3. **客户端 (Windows)**：修改 `config.json` 中的网关 IP，运行即可。