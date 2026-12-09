# AI Town - AI 小镇模拟

构建一个虚拟的可交互的开放世界，接入 llm 在世界中探索交互，有如将 llm 圈养一般。

## 编译运行方法

使用 cmake 在根目录下运行以下命令编译：

```cmake
cmake -G "MinGW Makefiles" -S . -B build/
cmake --build build
```

后运行：

```
./bin/main
```

## llm 接入方法

支持两种方法：

- openai 格式的 api 调用
- 基于 llama 的本地模型调用

根据 `.env.example` 配置 `.env` 文件即可。
