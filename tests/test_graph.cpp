// ============================================================
// test_graph.cpp —— 图模块独立测试（纯 C++，无 Qt 依赖）
//
// 编译运行（任选其一）：
//   CMake:  cmake -S . -B build && cmake --build build --target test_graph && ctest --test-dir build
//   g++:    g++ -std=c++17 -Wall -Wextra -Isrc/graph tests/test_graph.cpp ^
//           src/graph/Graph.cpp src/graph/Dijkstra.cpp -o build/test_graph.exe
//
// 所有预期值均为人工推算，非程序生成。
// ============================================================

#include "Graph.h"
#include "Dijkstra.h"

#include <cstdio>

using graph::Graph;
using graph::PathResult;

static int gPassed = 0;
static int gFailed = 0;

#define CHECK(cond)                                                        \
    do {                                                                   \
        if (cond) {                                                        \
            ++gPassed;                                                     \
        } else {                                                           \
            ++gFailed;                                                     \
            std::printf("  [FAIL] %s:%d  %s\n", __FILE__, __LINE__, #cond);\
        }                                                                  \
    } while (0)

// 辅助：校验路径合法性（首尾正确、相邻两点确有边由总距离推断——这里只查序列）
static void expectPath(const PathResult& r, const std::vector<int>& ids) {
    CHECK(r.reachable);
    CHECK(r.placeIds == ids);
}

int main() {
    // ---------- 用例 1：绕行优于直连 ----------
    // A-B 100, B-C 100, A-C 250：A->C 最短为 A-B-C = 200，而非直连 250。
    {
        Graph g;
        g.addVertex(1); g.addVertex(2); g.addVertex(3);
        CHECK(g.addEdge(1, 2, 100));
        CHECK(g.addEdge(2, 3, 100));
        CHECK(g.addEdge(1, 3, 250));
        CHECK(g.vertexCount() == 3);
        CHECK(g.edgeCount() == 3);

        const PathResult r = graph::shortestPath(g, 1, 3);
        expectPath(r, {1, 2, 3});
        CHECK(r.totalDistance == 200.0);
        CHECK(r.roadSegments() == 2);
    }

    // ---------- 用例 2：直连优于绕行 ----------
    // A-B 100, B-C 100, A-C 150：A->C 最短为直连 150。
    {
        Graph g;
        g.addVertex(1); g.addVertex(2); g.addVertex(3);
        g.addEdge(1, 2, 100);
        g.addEdge(2, 3, 100);
        g.addEdge(1, 3, 150);
        const PathResult r = graph::shortestPath(g, 1, 3);
        expectPath(r, {1, 3});
        CHECK(r.totalDistance == 150.0);
        CHECK(r.roadSegments() == 1);
    }

    // ---------- 用例 3：起点等于终点 ----------
    {
        Graph g;
        g.addVertex(7);
        const PathResult r = graph::shortestPath(g, 7, 7);
        expectPath(r, {7});
        CHECK(r.totalDistance == 0.0);
        CHECK(r.roadSegments() == 0);
    }

    // ---------- 用例 4：不连通 ----------
    {
        Graph g;
        g.addVertex(1); g.addVertex(2); g.addVertex(3); g.addVertex(4);
        g.addEdge(1, 2, 50);   // {1,2} 与 {3,4} 两个连通分量
        g.addEdge(3, 4, 60);
        const PathResult r = graph::shortestPath(g, 1, 4);
        CHECK(!r.reachable);
        CHECK(r.placeIds.empty());
        CHECK(r.totalDistance == 0.0);
        CHECK(r.roadSegments() == 0);
    }

    // ---------- 用例 5：孤立顶点（度数为 0） ----------
    {
        Graph g;
        g.addVertex(1); g.addVertex(9);
        const PathResult r = graph::shortestPath(g, 1, 9);
        CHECK(!r.reachable);
    }

    // ---------- 用例 6：地点编号不连续 ----------
    // 编号 5, 100, 37, 2 必须先映射为内部下标 0..3，算法才能正确工作。
    // 边：5-100 10, 100-37 20, 5-2 30, 2-37 5
    // 5->37: 直接路径 5-100-37 = 30；绕行 5-2-37 = 35 -> 取 30。
    {
        Graph g;
        g.addVertex(5); g.addVertex(100); g.addVertex(37); g.addVertex(2);
        CHECK(g.addEdge(5, 100, 10));
        CHECK(g.addEdge(100, 37, 20));
        CHECK(g.addEdge(5, 2, 30));
        CHECK(g.addEdge(2, 37, 5));

        const PathResult r = graph::shortestPath(g, 5, 37);
        expectPath(r, {5, 100, 37});
        CHECK(r.totalDistance == 30.0);

        // 反向查询（无向性）
        const PathResult rr = graph::shortestPath(g, 37, 5);
        expectPath(rr, {37, 100, 5});
        CHECK(rr.totalDistance == 30.0);

        // 2->100：2-5-100 = 40；2-37-100 = 25 -> 取 25
        const PathResult r2 = graph::shortestPath(g, 2, 100);
        expectPath(r2, {2, 37, 100});
        CHECK(r2.totalDistance == 25.0);
    }

    // ---------- 用例 7：多条等长最短路线，返回任意一条合法路线 ----------
    // 菱形：A-B 10, A-C 10, B-D 10, C-D 10。A->D 两条等长路线均为 20。
    {
        Graph g;
        g.addVertex(1); g.addVertex(2); g.addVertex(3); g.addVertex(4);
        g.addEdge(1, 2, 10);
        g.addEdge(1, 3, 10);
        g.addEdge(2, 4, 10);
        g.addEdge(3, 4, 10);

        const PathResult r = graph::shortestPath(g, 1, 4);
        CHECK(r.reachable);
        CHECK(r.totalDistance == 20.0);
        const bool viaB = (r.placeIds == std::vector<int>{1, 2, 4});
        const bool viaC = (r.placeIds == std::vector<int>{1, 3, 4});
        CHECK(viaB || viaC);  // 两条等长路线任一合法（本实现取先发现者：经 2）
        std::printf("  等长路线实现选择: 经 %s\n", viaB ? "顶点2" : "顶点3");
    }

    // ---------- 用例 8：多级绕行（4 跳路径） ----------
    // 链 1-2(1), 2-3(1), 3-4(1), 4-5(1) 与捷径 1-5(10)：1->5 应走链 4 段 = 4。
    {
        Graph g;
        for (int id = 1; id <= 5; ++id) g.addVertex(id);
        g.addEdge(1, 2, 1);
        g.addEdge(2, 3, 1);
        g.addEdge(3, 4, 1);
        g.addEdge(4, 5, 1);
        g.addEdge(1, 5, 10);
        const PathResult r = graph::shortestPath(g, 1, 5);
        expectPath(r, {1, 2, 3, 4, 5});
        CHECK(r.totalDistance == 4.0);
    }

    // ---------- 用例 9：非法边全部被拒绝 ----------
    {
        Graph g;
        g.addVertex(1); g.addVertex(2);
        CHECK(!g.addEdge(1, 1, 100));    // 自环
        CHECK(!g.addEdge(1, 2, 0));      // 零长度
        CHECK(!g.addEdge(1, 2, -5));     // 负长度
        CHECK(!g.addEdge(1, 99, 10));    // 端点 99 不存在
        CHECK(g.addEdge(1, 2, 10));      // 合法
        CHECK(!g.addEdge(2, 1, 20));     // A-B 与 B-A 重复
        CHECK(g.edgeCount() == 1);
    }

    // ---------- 用例 10：重复顶点被拒绝 ----------
    {
        Graph g;
        CHECK(g.addVertex(1));
        CHECK(!g.addVertex(1));
        CHECK(g.vertexCount() == 1);
    }

    // ---------- 用例 11：端点不在图中 ----------
    {
        Graph g;
        g.addVertex(1);
        const PathResult r = graph::shortestPath(g, 1, 42);
        CHECK(!r.reachable);
    }

    // ---------- 用例 12：道路变化后重建图，重新查询结果更新 ----------
    // 模拟「修改道路长度后必须重建图」的业务规则。
    {
        Graph g;
        g.addVertex(1); g.addVertex(2); g.addVertex(3);
        g.addEdge(1, 2, 10);
        g.addEdge(2, 3, 10);
        g.addEdge(1, 3, 25);
        CHECK(graph::shortestPath(g, 1, 3).totalDistance == 20.0);  // 经 2

        // 业务上把 1-2 改长为 100：删除道路(1,2)后重建等价新图
        Graph g2;
        g2.addVertex(1); g2.addVertex(2); g2.addVertex(3);
        g2.addEdge(1, 2, 100);
        g2.addEdge(2, 3, 10);
        g2.addEdge(1, 3, 25);
        CHECK(graph::shortestPath(g2, 1, 3).totalDistance == 25.0);  // 改走直连
    }

    // ---------- 用例 13：五点六边手工验算（含两处中间决策） ----------
    //        2
    //      5/ \7
    //      1   4
    //      3\ /2
    //        5      边表: 1-2:5, 2-4:7, 1-3:3, 3-5:2, 5-4:2, 1-5:8
    // 手算 1->4: 经2 = 12; 经3-5 = 3+2+2 = 7; 直连1-5-4 = 8+2 = 10 -> 最短 7
    {
        Graph g;
        for (int id = 1; id <= 5; ++id) g.addVertex(id);
        g.addEdge(1, 2, 5);
        g.addEdge(2, 4, 7);
        g.addEdge(1, 3, 3);
        g.addEdge(3, 5, 2);
        g.addEdge(5, 4, 2);
        g.addEdge(1, 5, 8);
        const PathResult r = graph::shortestPath(g, 1, 4);
        expectPath(r, {1, 3, 5, 4});
        CHECK(r.totalDistance == 7.0);
        CHECK(r.roadSegments() == 3);
    }

    std::printf("\n===== 测试汇总: 通过 %d / 失败 %d =====\n", gPassed, gFailed);
    return gFailed == 0 ? 0 : 1;
}
