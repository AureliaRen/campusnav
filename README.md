# CampusNav —— 校园导航与路线规划系统

校园导航与路线规划课程项目。以校园地图为载体，实现地点管理、道路管理、
地点查询与最短路线规划：邻接表存储图，自行实现 Dijkstra 算法，QGraphicsView 绘制示意地图。

支持两个校区（东校区 / 西校区），两张图独立建图与计算，界面左侧切换。

> 地图数据为**真实校园数据**：地点坐标取自 OpenStreetMap（ODbL 许可）实测经纬度，
> 道路不是「两点连直线」，而是**沿校内真实步行路网走的折线**——先把 OSM 的
> footway/path/steps/pedestrian/cycleway/service 路网投影到逻辑画布，对每对地点
> 求路网最短路，再用最小生成骨架 + 度数补齐选出要画的道路，最后把走线节点存进
> `road_point` 表作为折点。因此地图上的每条路都贴着校园里真实存在的道路，
> 长度也是沿路网累加的真实米数（含两端地点到路网的引线段）。
>
> 地图本身仍是二维示意图（节点 + 折线），不含卫星底图——这是课程"基础版不要求
> 真实地图底图"的取舍。仓库同时保留 sql/seed_data.sql（教学模拟数据）作为备选。
>
> **新增地点可直接在地图上取点**：地点新增/修改对话框里有「在地图上取点…」，
> 弹出的地图内左键单击即取该点坐标并回填（保留一位小数），不必手工换算 1000×700
> 的像素坐标。注意新地点入库后**还不会连上任何道路**——要到「道路管理」里给它新增
> 道路，它才会进入路网参与最短路计算；在此之前查询会提示「暂无可达路线」。
>
> **也可以让程序自己接**：新增地点对话框里的「保存后自动连入路网（推荐）」默认勾选，
> 保存后会沿校园步道（`sql/path_network.sql` 里的 `campus_path_node/edge`，来自 OSM
> 步行路网）吸附并自动铺 2~3 条带折点的道路，新地点立刻能查路线。前提是先导入
> `path_network.sql`；没导、或新地点离步道超过 400 米，就退回手工新增道路。
>
> 新增道路时长度不用手算：选完两端点会按「画布距离 × 校区米/像素（东校区 1.6714、
> 西校区 1.2578）× 1.25 步行绕行系数」预填，可随时手改，以填的值为准。

## 1. 开发环境

| 组件 | 版本 | 说明 |
|------|------|------|
| OS | Windows 11 | 64 位 |
| Qt | 6.11.2（D:\Qt\6.11.2\mingw_64） | 开源版，MinGW 套件 |
| 编译器 | MinGW-w64 13.1.0（D:\Qt\Tools\mingw1310_64） | 与 Qt 套件保持一致 |
| CMake | 3.30.5（D:\Qt\Tools\CMake_64） | Ninja 在 D:\Qt\Tools\Ninja |
| MySQL | 8.0.44 | 本机部署 |
| QMYSQL 驱动 | 已编译安装到 plugins\sqldrivers | 见第 5 节 |
| 字体 | MiSans（可选） | 界面优先使用 MiSans，未安装时自动降级 Noto Sans SC / 微软雅黑，不影响功能 |

## 2. 目录结构

```
CampusNav/
├── CMakeLists.txt          # 主构建脚本
├── config/
│   └── db_config.ini.example  # 数据库配置样例（复制为 db_config.ini 使用）
├── sql/
│   ├── schema.sql           # 建库建表（place / road / road_point / admin_user）
│   ├── seed_data_real.sql   # 真实数据：50 地点 + 85 道路 + 486 折点（两校区，OSM 实测）
│   ├── path_network.sql     # 参考步行路网：1297 节点 + 1563 边（新增地点自动连线用）
│   ├── seed_data.sql        # 教学模拟数据：18 地点 + 28 道路（备选）
│   ├── upgrade_v2_campus.sql # 从单校区旧库升级（加 campus 列，需 root）
│   └── create_app_user.sql  # 可选：最小权限应用账号
├── src/
│   ├── graph/              # ★ 纯 C++ 图模块：邻接表 + 自实现 Dijkstra（含手写二叉堆）
│   ├── model/              # 业务数据结构（Place 含 campus / Road 含折点 / MapData 按校区过滤）
│   ├── repository/         # 数据库访问（参数化 SQL）
│   ├── service/            # 业务校验、权限检查、图重建协调
│   ├── ui/                 # Qt Widgets 界面（主窗口 / 地图 / 管理页 / 对话框）
│   ├── util/               # 配置读取、PBKDF2 密码哈希
│   └── main.cpp
├── tests/
│   ├── test_graph.cpp      # 图算法独立测试（不依赖 Qt）
│   ├── seed_check.cpp      # 示例数据端到端抽查脚本（手动编译运行）
│   └── CMakeLists.txt      # test_graph 接入 CTest
├── resources/style.qss     # 全局样式
└── docs/                   # 需求文档、开发手册
```

## 3. 数据库初始化

```bash
# 1) 建库建表（生成 campus_nav 库）
mysql -u root -p < sql/schema.sql

# 2) 写入数据，二选一：
#    真实数据（50 地点 / 85 道路 / 486 折点 / 两校区，推荐）
mysql -u root -p < sql/seed_data_real.sql
#    或 教学模拟数据（18 地点 / 28 道路，单校区）
mysql -u root -p < sql/seed_data.sql

# 3)【可选，但想用「新增地点自动连入路网」就必须导】校园步行路网拓扑
mysql -u root -p < sql/path_network.sql

# 4)【可选，推荐】创建最小权限应用账号 campus_app
mysql -u root -p < sql/create_app_user.sql
```

管理员初始账号：`admin` / `admin123`（密码以 PBKDF2-HMAC-SHA256 带盐哈希存储，非明文）。

> **从旧库升级**：若已有旧库，`sql/upgrade_v2_campus.sql` 加 campus 列（幂等），
> 再补 `road_point` 表与新的 campus 枚举（见 schema.sql）。应用账号 campus_app
> 只有 DML 权限，改表结构必须用 root。旧库没有 road_point 表时程序会自动降级为
> 「道路按端点直线绘制」，不会报错。

## 4. 连接配置

1. 复制 `config/db_config.ini.example` 为 `config/db_config.ini`；
2. 填入本机 MySQL 的地址、端口、库名、账号、密码；
3. 把 `db_config.ini` 放到可执行文件同目录的 `config/` 下（或运行目录下）。

真实密码只存在于 `db_config.ini`，源码与仓库中不出现。

## 5. QMYSQL 驱动准备（Qt 官方安装包默认不带，必做一次）

1. Qt 在线安装器中，勾选所选 Qt 版本下的 **Sources**（源码）组件；
2. 打开 Qt 自带的命令行（或手动配置 PATH 指向 Qt 的 MinGW 与 CMake）：
   ```bash
   cd <Qt源码目录>/6.x.x/Src/qtbase/src/plugins/sqldrivers
   cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release ^
         -DMySQL_ROOT="<MySQL安装目录>" -DCMAKE_INSTALL_PREFIX=<任意输出目录>
   cmake --build build
   ```
3. 把生成的 `plugins/sqldrivers/qsqlmysql.dll` 复制到：
   `<Qt安装目录>/<版本>/mingw_64/plugins/sqldrivers/`（或应用目录 `plugins\sqldrivers\`）；
4. 同时把运行时依赖三件套复制到位（缺一会导致 QMYSQL 报 Driver not loaded）：
   `<MySQL安装目录>/bin/libmysql.dll`、`libssl-3-x64.dll`、`libcrypto-3-x64.dll`，
   复制到应用运行目录（本项目已随仓库放好，见 `build/` 与 `build/sqldrivers/`）。

验证：运行程序后状态栏会显示连接摘要；驱动缺失时程序给出中文提示并退出。

## 6. 编译与运行

> ⚠️ **中文路径问题（必读）**：源码位于含中文的路径时，MinGW 编译器在 CMake
> 编译器识别阶段就会因参数编码问题失败。**必须先建一个 ASCII 路径的目录联接**，
> 所有构建命令走联接路径（源码仍以原目录为准，联接只是同一文件夹的另一个入口）：
>
> ```powershell
> # 管理员 PowerShell，执行一次即可
> New-Item -ItemType Junction -Path 'D:\CampusNav' -Target '<本工程绝对路径>'
> ```

```bash
cd /d/CampusNav
cmake -S . -B build -G Ninja \
  -DCMAKE_MAKE_PROGRAM="D:/Qt/Tools/Ninja/ninja.exe" \
  -DCMAKE_CXX_COMPILER="D:/Qt/Tools/mingw1310_64/bin/g++.exe" \
  -DCMAKE_PREFIX_PATH="D:/Qt/6.11.2/mingw_64"
cmake --build build
```

运行（需要能找到 Qt DLL 与 MinGW 运行库，libmysql.dll 已复制在 build 目录）：

```bash
PATH="/d/Qt/6.11.2/mingw_64/bin:/d/Qt/Tools/mingw1310_64/bin:$PATH" ./build/CampusNav.exe
```

Windows 日常使用推荐双击项目根目录的 `start.bat`：脚本自动把 Qt DLL 目录加入
PATH，并从项目根目录启动（程序按相对路径读取 `config/db_config.ini`，
从其他目录启动会提示找不到数据库配置）。

> 提示：Qt/MySQL 均未安装时，`src/graph` 模块与 `tests` 仍可用任意 MinGW g++ 单独编译
> （纯 C++，无 Qt 依赖）：
> ```bash
> g++ -std=c++17 -Wall -Wextra -Isrc/graph tests/test_graph.cpp src/graph/Graph.cpp src/graph/Dijkstra.cpp -o test_graph.exe
> ```

## 7. 测试

```bash
# 图算法单元测试（运行时执行 58 项断言，人工推算预期值）
cmake --build build --target test_graph
ctest --test-dir build -R graph_unit_tests -V

# 示例数据端到端抽查（手动编译，需 MySQL 已灌入 seed 数据无关，纯算法校验）
g++ -std=c++17 -Wall -Wextra -Isrc/graph tests/seed_check.cpp \
    src/graph/Graph.cpp src/graph/Dijkstra.cpp -o build/seed_check.exe
./build/seed_check.exe
```

界面与数据库功能测试用例清单见《docs/需求文档.md》验收标准章节。

## 8. 常见问题

| 现象 | 原因与处理 |
|------|-----------|
| CMake 编译器识别阶段无声崩溃 / exit 127 | 源码在中文路径下，按第 6 节建 D:\CampusNav 联接后构建 |
| 启动提示「QMYSQL 驱动不可用」 | 按第 5 节编译并安装 mysql 插件 |
| 提示「数据库连接失败」 | MySQL 服务未启动，或 db_config.ini 填写错误 |
| 旧 MinGW（gcc 8.x）编译失败 | 用 Qt 自带 MinGW 13.x；旧版编译器对本工程部分写法支持不全 |
| 界面无样式 | style.qss 嵌在资源里，若改动需重新构建 |

## 9. 已知局限

- 基础版为单一管理员账号，无注册/找回密码；
- 道路均为双向（无向图），不支持单行道；
- 地点坐标可表单输入，也可在地图上单击取点；图元拖拽移动未实现；
- 最短路径为静态最短距离，未考虑实时人流；
- 两个校区的道路网**互不相连**：跨校区不能修路，跨校区查询直接判不可达
  （真实校区间交通不属于校园内部步行网络）；
- 地图为二维示意图，不含卫星底图与建筑轮廓；
- 东校区 30 个地点、西校区 20 个地点，合计 50 个；
- 道路长度是 OSM 人行道网络的最短步行距离，不含门禁、施工、单行等实际约束；
- 少数道路的绕行比偏大（最坏 4.9×），因为 OSM 里该区域的校内通道本就稀疏，
  地点只能吸附到较远的主路上——这是数据本身的真实情况，不是算法误差。
- 新增地点自动连入路网的各项阈值（吸附 400 m、最多 3 条、单条 15~1200 m 等）是经验值，
  未做参数敏感性分析；离步道较远的地点附近可能不触发自动连线，此时手工建路即可；
- 代码审查已完成（2026-11-29）：比例尺已收到 `Campus::metersPerPixel()` 单一真源，
  自动连线改复用 `graph::shortestPathTree()`（不再有第二份 Dijkstra），
  上一版列出的四处重复全部清理完毕；审查同时修掉五处真缺陷，
  其中一条是「编辑对话框不改任何字段直接保存会误报目标不存在」
  （`numRowsAffected()` 取的是 Changed 而非 Matched，已在连接选项加 `CLIENT_FOUND_ROWS`）。
  改动明细见《开发手册》§12。
