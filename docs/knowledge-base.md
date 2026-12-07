# TankTrouble 0.1.0 开发交接

TankTrouble 客户端是面向 Linux 桌面的 C++17 / GTK 3 游戏。客户端和服务端的配套源码分支均为 `feat/maze-spawns`。离线玩法只需客户端。联网时，每位玩家运行一个客户端，由同一台服务端判定移动、命中、出生位置和比分。服务端使用 MySQL 或 MariaDB 保存玩家数据。[服务端安装与数据库配置](https://github.com/xiaopeng-he/TankTroubleServer/blob/feat/maze-spawns/README.md)

## 在 Ubuntu 或 Debian 上构建

已验证的打包平台是 Debian 13 amd64。Ubuntu 可使用下列 APT 依赖从源码构建，需 CMake 3.19 或更新版本。运行游戏需要图形桌面，中文字体用于显示菜单和玩家提示。

```bash
sudo apt update
sudo apt install git build-essential cmake pkg-config patch libgtkmm-3.0-dev fonts-noto-cjk
git clone --branch feat/maze-spawns --recurse-submodules https://github.com/xiaopeng-he/TankTrouble.git
cd TankTrouble
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/TankTrouble
```

已有工作副本可用 `git submodule update --init --recursive` 补齐固定版本的 `ev`。CMake 在构建目录的 `_deps` 副本上应用连接清理补丁。维护补丁时修改仓库中的补丁文件即可。[ev 构建步骤](../cmake/Ev.cmake) · [连接清理补丁](../cmake/ev-connection-cleanup.patch)

## 生成和安装 Debian 包

发版时从干净源码使用新的构建目录，避免沿用旧版本的目标文件。以下命令在 Debian 13 amd64 的客户端仓库根目录执行。

```bash
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build-release --parallel
ctest --test-dir build-release --output-on-failure
cpack --config build-release/CPackConfig.cmake -G DEB -B build-release/packages
sudo apt install ./build-release/packages/tanktrouble_0.1.0_amd64.deb
TankTrouble
```

也可从桌面应用菜单启动。此包依赖 `libgtkmm-3.0-1t64`、`libc6 >= 2.41` 和 `libstdc++6 >= 14`。其他系统可按上节从源码构建。[打包配置](../CMakeLists.txt)

## 游玩与联机

| 入口 | 操作与回合规则 |
| --- | --- |
| 射击练习 | 方向键或 WASD 驾驶，空格开火。先直射，再沿金色指引打反弹弹。击中自己时重试当前关，完成两关后进入随机迷宫自由练习。 |
| 单人游戏 | 与 Agent Smith 对战。轻松难度下，AI 的闪避和进攻决策间隔更长。与练习共用驾驶按键。 |
| 同屏双人 | 玩家 1（红）使用 WASD 和空格，玩家 2（青）使用方向键和回车。最后存活的一方得 1 分，双方同时出局为平局。新回合换图并补满弹药。 |
| 联网对战 | 登录后创建或加入 2、3、4 人房间，满员自动开局。提前出局可观战，下一回合重新加入。大厅显示累计得分，房间另计比分。 |

三个离线模式都可按 Esc 暂停。联网时回合持续进行。随机迷宫中任意两辆坦克的出生点沿走廊至少相隔四格，二者之间至少需要转一次弯，每辆坦克初始朝向相邻的开放通道。两关教学使用固定地图。

同机联调时先启动配套服务端，打开客户端，选择联网入口，输入昵称并保留默认地址 `127.0.0.1` 和 TCP 端口 `8080`。异机玩家填写服务端可达的 IPv4 地址。服务端需要同时开放配置的 TCP 端口与其后一个 UDP 端口，默认分别为 TCP 8080、UDP 8081。客户端完成 TCP 登录和 UDP 握手后才进入大厅。断线后可在保留原参数的登录页重新连接。[服务端启动步骤](https://github.com/xiaopeng-he/TankTroubleServer/blob/feat/maze-spawns/README.md)

## 修改玩法时从哪里入手

| 改动 | 入口与边界 |
| --- | --- |
| 输入、菜单、HUD | `main.cc` 启动 GTK，`Window.cc` 管理页面和按键。`view/GameView.cc` 显示弹药、比分和回合状态，`view/component/GameArea.cc` 绘制战场。`Controller::getArenaFrame()` 向视图提供物体快照和地图代次，出局光环跟随已见坦克在该代次的最后位置。 |
| 离线模拟与 AI | `controller/LocalController.cc` 以 10 毫秒步长推进模拟并结算回合。`controller/PracticeLayout.h` 定义教学布局，`smithAI/` 管理寻路、攻击和闪避。 |
| 迷宫、驾驶、炮弹 | `Maze::spawnPositions()` 选择出生点，`Tank.cc`、`Shell.cc`、`Block.cc` 处理运动和碰撞。服务端的 `game/` 有对应实现。更改两端都应生效的规则时，同步修改并测试两个仓库。 |
| 联机与协议 | 客户端 `controller/OnlineController.cc` 发送操作、接收房间消息与战场快照。服务端 `server/Manager.cc` 管理房间，`server/GameRoom.cc` 推进对局。修改消息字段时检查两仓 `protocol/`。旧服务端省略可选弹药字段时，客户端隐藏联机弹药显示。 |

## 回归验证

客户端 CTest 可在没有图形桌面或游戏服务端的环境运行。`practice_course` 验证教学命中条件，`wall_steering` 验证碰撞和贴墙驾驶，`local_duel` 覆盖双席输入、判分与出生点，`knockout_effects` 验证出局提示的生命周期，`connection_cleanup` 检查 Linux 连接资源回收。[客户端测试](../tests)

涉及大厅、断线或观战的修改，还要在真实 GTK 客户端上联调。用两个不同昵称进同一房间，打完一局并检查下一局重生和比分。需要验证提前出局后的观战时使用三人或四人房。服务端重启后，在原客户端重连并确认可以再次进房。
