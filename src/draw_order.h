#pragma once
// ============================================================================
// draw_order.h —— 绘制顺序（Unity sortingOrder）唯一真值表 + 砖流归并器
//
// 原版 ADOFAI 的 2D 叠放**完全**由 Renderer.sortingOrder 决定：数值越大越后画，
// 也就压在上面。以前我们这边是"谁先 push 谁先画"，于是每个新特效都要单独猜一次
// 它该在砖之上还是砖之下（终点门被 push 进 world_sprites_ 就成了"永远最上层"）。
// 这里把这条规则集中成一处，所有绘制点只许按 `原版 order` 申请槽位，不许再各自
// 决定先后。
//
// 真值来源（反编译源码，temp\evidence\adofai_src）：
//   scrLevelMaker.cs:165-167   int num = 100 + (count - i); num *= 5; SetSortingOrder(num)
//                              ⇒ 砖 i 的 order = 5*(100 + N - i)：索引越小越靠上，
//                                相邻两砖差 5（所以一个子层最多只能用 +4，
//                                +5 就已经压到前一块砖身上了）
//   scrFloor.cs:1765           outlineSprite       = 砖 + 1
//   scrFloor.cs:1775           topGlow             = 砖 + 10
//   scrFloor.cs:1784           bottomGlow          = 砖 - 10 - 2
//   scrFloor.cs:1792           iconsprite          = 砖 + 2
//   scrFloor.cs:1529-1533      SpawnPortalParticles（SpawnPortalParticles → animatedPortalPrefab）：
//                              glowSprite = 砖 + 1 / 粒子 = 砖 + 2 / cap = 砖 + 3 / icon = 砖 + 4
//   scrHoldRenderer.cs:72      Hold 网格            = 起砖 + 200
//   scrHoldRenderer.cs:363     Hold 末圆            = 起砖 + 5
//   scrLevelMaker.cs:908       轨道虚线            = 砖 + 6
//   scrObjectDecoration.cs:143 装饰               = -depth（depth>=0 走 "Bg" 图层）
// ============================================================================

#include <cstddef>
#include <limits>
#include <vector>

namespace draw_order {

// 砖 i（0 起）的 sortingOrder。SRC: scrLevelMaker.cs:165-167
inline int floor_order(int idx, int n_floors) {
    return 5 * (100 + (n_floors - idx));
}

// 相对所属砖的子层偏移。全部来自上面注释里的源码行，禁止在此之外另造数。
enum Sub : int {
    kBottomGlow = -12,       // 砖 - 10 - 2
    kOutline = 1,            // 砖 + 1
    kPortalGlow = 1,         // 砖 + 1（终点门紫环）
    kIcon = 2,               // 砖 + 2（Twirl/Swirl 图标）
    kPortalParticles = 2,    // 砖 + 2
    kPortalCap = 3,          // 砖 + 3（终点门白盘）
    kPortalIcon = 4,         // 砖 + 4
    kHoldEnd = 5,            // 砖 + 5
    kLine = 6,               // 砖 + 6
    kTopGlow = 10,           // 砖 + 10（点亮光晕）
    kHold = 200,             // 砖 + 200
};

// 区间 [lo, hi) 内 order 单调不减时，返回第一条 order > k 的下标（插入点）。
// 砖实例流是"谱尾→谱头"发射的，order 随之单调递增，正好满足前提。
inline size_t upper_index(const std::vector<int>& inst_order, size_t lo, size_t hi, int k) {
    size_t a = lo, b = hi;
    while (a < b) {
        const size_t m = a + (b - a) / 2;
        if (inst_order[m] > k) b = m; else a = m + 1;
    }
    return a;
}

// 前缀实例（背景闪白之类，画在砖之前的）用一个"比谁都小"的 order 占位。
inline int prefix_order() { return std::numeric_limits<int>::min(); }

}  // namespace draw_order
