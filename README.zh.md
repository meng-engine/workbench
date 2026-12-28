# workbench

The base of an interface people and agents share, made of plugins: which there are, what each may do, how each runs, and what becomes of it.

人与 Agent 共用的界面底座：界面由插件组成，有哪些、各能做什么、怎样运行、发生了什么，都可以查到。

## 标志性特性

| 特性 | 标注 | 证据 |
|---|---|---|
| **人与 Agent 用同一份清单**：插件的操作就是它的目录，视图显示的是同一份事实 | 预览 | [plugin_test](tests/plugin_test.cpp) |
| **插件不越过它声明的范围，也不越过作者的权限**：每个操作都在清单的效果与作者的级别之内判定 | 预览 | [host_test](tests/host_test.cpp)、[scaffold_test](tests/scaffold_test.cpp) |
| **三种运行方式**：内建；自有上下文的脚本；有界限、结束后重新启动的独立程序 | 预览 | [service_test](tests/service_test.cpp) |
| **运行中更换**：保留状态重新装载，或者拒绝而不改变任何东西 | 预览 | [scaffold_test](tests/scaffold_test.cpp) |

## 开始

```cpp
import workbench;

workbench::PluginHost plugins({.product = "notes"});
plugins.discover("plugins");
plugins.enable("contrast");
for (auto* subject : plugins.subjects()) { /* 同样提供给 Agent 与视图 */ }
```

## 布局

| 目录 | 内容 |
|---|---|
| [src](src) | `workbench`：清单、宿主、脚本、程序、新插件最初的文件与它的用例；不画任何东西 |
| [modules/view](modules/view) | `workbench.view`：谁做了什么，在做的时候看得见 |
| [modules/cts](modules/cts) | `workbench.cts`：一个插件必须做到什么，对任何由插件组成的程序都是同一组用例 |
| [docs](docs/README.md) | [设计](docs/design.zh.md)与各个主题 |
| [tools](tools) | `workbench-devtools`，本仓库的检查 |

## 状态

预览。未完成的任务见 [STATUS.md](STATUS.md)，局限见 [docs/status.md](docs/status.md)。位于 [magent](https://github.com/meng-engine/magent) 与 [mlibs](https://github.com/meng-engine/mlibs) 之上，由 Meng Studio 与桌面使用；omui 与 magent 不依赖它。Apache-2.0。
