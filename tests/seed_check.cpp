// seed_check.cpp —— 用 seed_data.sql 的 18 地点 28 道路做端到端算法抽查
#include "Graph.h"
#include "Dijkstra.h"
#include <cstdio>
using namespace graph;
int main() {
    Graph g;
    for (int i = 1; i <= 18; ++i) g.addVertex(i);
    struct E { int a, b; double w; };
    const E es[] = {
        {1,18,180},{1,11,220},{2,17,150},{2,6,260},{3,14,160},{3,12,200},{3,16,150},
        {4,9,120},{4,8,260},{5,18,150},{5,6,200},{5,7,180},{5,13,170},{6,7,220},
        {6,17,180},{7,9,150},{8,9,200},{8,11,230},{8,12,280},{10,11,160},{10,12,170},
        {10,18,210},{13,14,120},{13,17,240},{14,15,140},{12,14,190},{15,16,90},{15,17,260}};
    for (const E& e : es) if (!g.addEdge(e.a, e.b, e.w)) { printf("BAD EDGE %d-%d\n", e.a, e.b); return 1; }
    printf("地点 %d，道路 %d\n", g.vertexCount(), g.edgeCount());

    // 抽查1：二号宿舍楼(16) -> 东校门(1)
    // 人工推算：16-15-14-13-5-18-1 = 90+140+120+170+150+180 = 850
    // （初版漏看 14-13 这条边误算 910，被程序纠正——详见开发手册 §9.2）
    PathResult r = shortestPath(g, 16, 1);
    printf("16->1 可达=%d 距离=%.0f 段数=%d 途经=", r.reachable, r.totalDistance, r.roadSegments());
    for (int id : r.placeIds) printf("%d ", id);
    printf("\n预期 850 经 16-15-14-13-5-18-1 -> %s\n",
           (r.totalDistance == 850 && r.placeIds.size() == 7) ? "PASS" : "FAIL");

    // 抽查2：西校门(2) -> 东校门(1) 横穿校区
    // 2-6-5-18-1 = 260+200+150+180 = 790; 2-17-13-5-18-1 = 150+240+170+150+180 = 890
    PathResult r2 = shortestPath(g, 2, 1);
    printf("2->1 可达=%d 距离=%.0f 预期790 -> %s\n", r2.reachable, r2.totalDistance,
           r2.totalDistance == 790.0 ? "PASS" : "FAIL");

    // 抽查3：起终相同 & 不可达（图连通，应全部可达）
    PathResult r3 = shortestPath(g, 7, 7);
    printf("7->7 距离=%.0f -> %s\n", r3.totalDistance, r3.totalDistance == 0 ? "PASS" : "FAIL");
    return 0;
}
