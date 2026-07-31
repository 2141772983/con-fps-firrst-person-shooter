// shooter.cpp : 命令行第一人称视角射击游戏 (FPS) 核心渲染与控制文件
// 基于 2D Raycasting (光线追踪) 与 Win32 控制台引擎技术

#include <iostream>
#include <Windows.h>
#include <chrono>
#include <cmath>
#include <algorithm>
#include <vector>
#include "olcConsoleGameEngine.h"
using namespace std;

// 继承自 olcConsoleGameEngine，实现自定义的 3D FPS 渲染与游戏逻辑类
class OneLoneCoder_UltimateFPS : public olcConsoleGameEngine
{
public:
    OneLoneCoder_UltimateFPS()
    {
        // 设置控制台窗口显示的标题
        m_sAppName = L"Ultimate First Person Shooter";
    }

    // =========================================================================
    // 1. 游戏初始化函数：在引擎启动时调用一次，用于搭建地图与初始化数据
    // =========================================================================
    virtual bool OnUserCreate() override
    {
        map.clear(); // 清空地图字符串，精确保留用户设计的 32列 x 30行 迷宫地图

        // 定义 32 列 x 30 行迷宫，字符 '#' 代表实体墙壁，'.' 代表空旷可通行道路
        map += L"################################"; // 行 0 (外墙)
        map += L"#..............##..............#"; // 行 1
        map += L"#..............................#"; // 行 2: 宽阔主干道 (Col 1~30 完全贯通)
        map += L"#....#.........##....#.........#"; // 行 3
        map += L"#..............................#"; // 行 4
        map += L"#.........#....##.........#....#"; // 行 5
        map += L"#......#.......##......#.......#"; // 行 6
        map += L"#.........#...............#....#"; // 行 7
        map += L"######.........#######.........#"; // 行 8
        map += L"#..............##..............#"; // 行 9
        map += L"#######........########........#"; // 行 10
        map += L"#..............................#"; // 行 11
        map += L"#........########........#######"; // 行 12
        map += L"#..............##..............#"; // 行 13
        map += L"#..............##..............#"; // 行 14
        map += L"#..............................#"; // 行 15
        map += L"#..............##..............#"; // 行 16
        map += L"#....#.........##....#.........#"; // 行 17
        map += L"#..............................#"; // 行 18
        map += L"#.........#....##.........#....#"; // 行 19
        map += L"#......#.......##......#.......#"; // 行 20
        map += L"#.........#...............#....#"; // 行 21
        map += L"######.........................#"; // 行 22
        map += L"#..............##..............#"; // 行 23
        map += L"#######........########........#"; // 行 24
        map += L"#..............................#"; // 行 25
        map += L"#........########........#######"; // 行 26
        map += L"#..............................#"; // 行 27
        map += L"#..............##..............#"; // 行 28
        map += L"################################"; // 行 29 (外墙，共 30 行)

        return true;
    }

    // =========================================================================
    // 2. 游戏帧更新主循环：每帧自动调用，处理键盘输入、物理碰撞、光线追踪与绘图
    // =========================================================================
    virtual bool OnUserUpdate(float fElapsedTime) override
    {
        // ---------------------------------------------------------------------
        // 2.1 输入处理：视角左右旋转控制 (角速度为 1.2 rad/s)
        // ---------------------------------------------------------------------
        if (m_keys[L'A'].bHeld)
            fPlayerA -= (1.2f) * fElapsedTime; // 按 A 键：视角逆时针向左旋转
        if (m_keys[L'D'].bHeld)
            fPlayerA += (1.2f) * fElapsedTime; // 按 D 键：视角顺时针向右旋转

        // ---------------------------------------------------------------------
        // 2.2 输入处理：四向移动向量计算 (前/后/左平移/右平移)
        // ---------------------------------------------------------------------
        float fMoveSpeed = 5.0f; // 玩家行走移动速度
        float fRadius = 0.35f;   // 玩家物理碰撞体半径（防止贴墙穿模）

        float fMoveVectorX = 0.0f;
        float fMoveVectorY = 0.0f;

        // W 键：按当前朝向向前移动
        if (m_keys[L'W'].bHeld)
        {
            fMoveVectorX += sinf(fPlayerA);
            fMoveVectorY += cosf(fPlayerA);
        }
        // S 键：按当前朝向向后退
        if (m_keys[L'S'].bHeld)
        {
            fMoveVectorX -= sinf(fPlayerA);
            fMoveVectorY -= cosf(fPlayerA);
        }
        // Q 键：向左侧平移 (Strafe Left)
        if (m_keys[L'Q'].bHeld)
        {
            fMoveVectorX -= cosf(fPlayerA);
            fMoveVectorY += sinf(fPlayerA);
        }
        // E 键：向右侧平移 (Strafe Right)
        if (m_keys[L'E'].bHeld)
        {
            fMoveVectorX += cosf(fPlayerA);
            fMoveVectorY -= sinf(fPlayerA);
        }
        const float fTwoPI = 6.2831853f;
        if (fPlayerA < 0.0f)
            fPlayerA += fTwoPI; // 小于 0 时加一圈
        if (fPlayerA >= fTwoPI)
            fPlayerA -= fTwoPI; // 大于等于 2*PI 时减一圈
        // ---------------------------------------------------------------------
        // 2.3 物理运动：向量归一化与分轴碰撞处理 (实现贴墙平滑滑动防卡墙)
        // ---------------------------------------------------------------------
        if (fMoveVectorX != 0.0f || fMoveVectorY != 0.0f)
        {
            // 归一化移动向量长度，确保斜向移动（如同时按 W 和 E）不会加倍提速
            float fLen = sqrtf(fMoveVectorX * fMoveVectorX + fMoveVectorY * fMoveVectorY);
            fMoveVectorX /= fLen;
            fMoveVectorY /= fLen;

            // 计算该帧期望到达的新位置坐标
            float fNewX = fPlayerX + fMoveVectorX * fMoveSpeed * fElapsedTime;
            float fNewY = fPlayerY + fMoveVectorY * fMoveSpeed * fElapsedTime;

            // --- X 轴方向独立碰撞检测 ---
            bool bCollisionX = false;
            for (float angle = 0; angle < 6.28318f; angle += 0.7854f) // 多方位辐射点扫描
            {
                float fCheckX = fNewX + cosf(angle) * fRadius;
                float fCheckY = fPlayerY + sinf(angle) * fRadius;
                if (fCheckX < 1.0f || fCheckX >= nMapWidth - 1.0f ||
                    map[(int)fCheckY * nMapWidth + (int)fCheckX] == L'#')
                {
                    bCollisionX = true; // X 轴撞墙，禁止 X 轴位移
                    break;
                }
            }
            if (!bCollisionX) fPlayerX = fNewX; // X 轴安全，更新 X 坐标

            // --- Y 轴方向独立碰撞检测 ---
            bool bCollisionY = false;
            for (float angle = 0; angle < 6.28318f; angle += 0.7854f)
            {
                float fCheckX = fPlayerX + cosf(angle) * fRadius;
                float fCheckY = fNewY + sinf(angle) * fRadius;
                if (fCheckY < 1.0f || fCheckY >= nMapHidth - 1.0f ||
                    map[(int)fCheckY * nMapWidth + (int)fCheckX] == L'#')
                {
                    bCollisionY = true; // Y 轴撞墙，禁止 Y 轴位移
                    break;
                }
            }
            if (!bCollisionY) fPlayerY = fNewY; // Y 轴安全，更新 Y 坐标

            // 边界硬安全锁：绝对禁止玩家进入最外层矩形墙骨 (第 0/31 列，第 0/29 行)
            if (fPlayerX < 1.2f) fPlayerX = 1.2f;
            if (fPlayerX > (float)nMapWidth - 1.2f) fPlayerX = (float)nMapWidth - 1.2f;
            if (fPlayerY < 1.2f) fPlayerY = 1.2f;
            if (fPlayerY > (float)nMapHidth - 1.2f) fPlayerY = (float)nMapHidth - 1.2f;
        }

        // ---------------------------------------------------------------------
        // 2.4 小地图在屏幕上的预留显示区域参数
        // ---------------------------------------------------------------------
        int nMinimapX = 1;
        int nMinimapY = 1;
        int nMinimapWidth = 32;
        int nMinimapHeight = 30;

        // ---------------------------------------------------------------------
        // 2.5 核心渲染引擎：逐列射线追踪 (Raycasting 3D 渲染)
        // ---------------------------------------------------------------------
        for (int x = 0; x < ScreenWidth(); x++)
        {
            // 根据屏幕当前列 x 计算对应光线在世界坐标系中的散发角度
            float fRayAngle = (fPlayerA - fFOV / 2.0f) + ((float)x / (float)ScreenWidth()) * fFOV;

            float fDistanToWall = 0.0f; // 射线到墙壁的距离
            bool bHitWall = false;      // 撞墙标志
            bool bBoundary = false;     // 墙角/墙块边缘标记 (用于画边缘立体线条)

            float fEyeX = sinf(fRayAngle); // 当前列射线的 X 方向单位向量
            float fEyeY = cosf(fRayAngle); // 当前列射线的 Y 方向单位向量

            // 沿着射线方向不断向前步进搜索墙体 (DDA 算法原理)
            while (!bHitWall && fDistanToWall < fDepth)
            {
                fDistanToWall += 0.02f; // 步进步长为 0.02 方格
                int nTestX = (int)(fPlayerX + fEyeX * fDistanToWall);
                int nTestY = (int)(fPlayerY + fEyeY * fDistanToWall);

                // 检查光线是否飞出地图边界
                if (nTestX < 0 || nTestX >= nMapWidth || nTestY < 0 || nTestY >= nMapHidth)
                {
                    bHitWall = true;
                    fDistanToWall = fDepth; // 标记为最远距离
                }
                else
                {
                    // 检测光线落点是否触碰到墙壁字符 '#'
                    if (map[nTestY * nMapWidth + nTestX] == L'#')
                    {
                        bHitWall = true;
                        
                        // --------- 墙角边缘判定 (Corner Detection) ---------
                        // 计算射线落点到墙方块 4 个顶点的矢量夹角，识别墙块边缘
                        vector<pair<float, float>> p;
                        for (int tx = 0; tx < 2; tx++)
                        {
                            for (int ty = 0; ty < 2; ty++)
                            {
                                float vy = (float)nTestY + ty - fPlayerY;
                                float vx = (float)nTestX + tx - fPlayerX;
                                float d = sqrt(vx * vx + vy * vy);
                                float dot = (fEyeX * vx / d) + (fEyeY * vy / d);
                                p.push_back(make_pair(d, dot));
                            }
                        }

                        // 按顶点与玩家距离近远排序
                        sort(p.begin(), p.end(), [](const pair<float, float>& left, const pair<float, float>& right) {
                            return left.first < right.first;
                        });

                        // 如果射线极度贴近顶点切线，判定击中了边缘
                        float fBound = 0.01f;
                        if (acos(p.at(0).second) < fBound) bBoundary = true;
                        if (acos(p.at(1).second) < fBound) bBoundary = true;
                    }
                }
            }

            // -----------------------------------------------------------------
            // 2.6 鱼眼镜头矫正 (Fisheye Lens Correction)
            // 垂直于视线的直线距离 = 实际距离 * cos(射线角度 - 玩家视角)
            // -----------------------------------------------------------------
            float fCorrectedDistance = fDistanToWall * cosf(fRayAngle - fPlayerA);

            // -----------------------------------------------------------------
            // 2.7 沉浸式低视角控制与透视高度计算
            // -----------------------------------------------------------------
            float fHorizon = ScreenHeight() * 0.22f; // 将地平线拉至屏幕 22% 顶部，产生俯视地面与逼真大壁效果
            float fWallScale = (float)ScreenHeight() * 1.5f / fCorrectedDistance;

            int nCeiling = (int)(fHorizon - fWallScale * 0.4f); // 计算墙顶天花板行号
            int nFloor = (int)(fHorizon + fWallScale * 1.6f);   // 计算墙底地面行号

            // 剪裁到屏幕范围
            if (nCeiling < 0) nCeiling = 0;
            if (nFloor >= ScreenHeight()) nFloor = ScreenHeight() - 1;

            // -----------------------------------------------------------------
            // 2.8 墙体材质与距离光照阴影 (Shading / Distance Fog)
            // 根据距离使用不同的 Unicode 填充块与明暗属性
            // -----------------------------------------------------------------
            wchar_t nShade = L' ';
            short nColor = FG_WHITE;

            if (fCorrectedDistance <= fDepth / 4.0f) { nShade = 0x2588; nColor = FG_WHITE; }     // █ (极近：亮白全块)
            else if (fCorrectedDistance < fDepth / 3.0f) { nShade = 0x2593; nColor = FG_GREY; }      // ▓ (较近：灰色三四块)
            else if (fCorrectedDistance < fDepth / 2.0f) { nShade = 0x2592; nColor = FG_GREY; }      // ▒ (中等：灰色半块)
            else if (fCorrectedDistance < fDepth) { nShade = 0x2591; nColor = FG_DARK_GREY; } // ░ (较远：暗灰单块)
            else { nShade = L' ';   nColor = FG_BLACK; }                                     // (极远：全黑)

            if (bBoundary) { nShade = L'|'; nColor = FG_BLACK; } // 墙角勾勒出黑色竖线

            // -----------------------------------------------------------------
            // 2.9 逐行绘制当前列的元素 (天花板 / 3D 墙壁 / 渐进地板)
            // -----------------------------------------------------------------
            for (int y = 0; y < ScreenHeight(); y++)
            {
                // 在 (1..32, 1..30) 区域清空，为后续绘制小地图留出干净空间
                if (x >= nMinimapX && x < nMinimapX + nMinimapWidth && y >= nMinimapY && y < nMinimapY + nMinimapHeight)
                {
                    Draw(x, y, L' ', FG_BLACK);
                }
                else if (y < nCeiling)
                {
                    Draw(x, y, L' ', FG_BLACK); // 天花板：暗色背景
                }
                else if (y >= nCeiling && y <= nFloor)
                {
                    Draw(x, y, nShade, nColor); // 3D 墙壁本体
                }
                else
                {
                    // 地板渐进透视纹理与光影变化
                    int nFloorHeight = max(1, ScreenHeight() - nFloor);
                    float b = 1.0f - ((float)(y - nFloor) / (float)nFloorHeight);

                    wchar_t nFloorShade = L' ';
                    short nFloorColor = FG_GREY;

                    // 根据近远程度挑选不同 ASCII 符打造网格地面效果
                    if (b < 0.25) { nFloorShade = L'='; nFloorColor = FG_WHITE; }
                    else if (b < 0.5) { nFloorShade = L'~'; nFloorColor = FG_GREY; }
                    else if (b < 0.75) { nFloorShade = L'.'; nFloorColor = FG_GREY; }
                    else if (b < 0.9) { nFloorShade = L'-'; nFloorColor = FG_DARK_GREY; }
                    else { nFloorShade = L' '; nFloorColor = FG_BLACK; }

                    Draw(x, y, nFloorShade, nFloorColor);
                }
            }
        }

        // ---------------------------------------------------------------------
        // 2.10 计算小地图上玩家朝向箭头的指示图标 (^ v < >)
        // ---------------------------------------------------------------------
        float fNormA = fPlayerA;
        // 将角度规范化至 [0, 2*PI) 范围内
        while (fNormA < 0.0f) fNormA += 2.0f * 3.14159265f;
        while (fNormA >= 2.0f * 3.14159265f) fNormA -= 2.0f * 3.14159265f;

        wchar_t cPlayerDir = L'v'; // 默认朝南
        if (fNormA >= 0.7854f && fNormA < 2.3562f) cPlayerDir = L'>';       // 朝东 (PI/4 ~ 3PI/4)
        else if (fNormA >= 2.3562f && fNormA < 3.9270f) cPlayerDir = L'^';  // 朝北 (3PI/4 ~ 5PI/4)
        else if (fNormA >= 3.9270f && fNormA < 5.4978f) cPlayerDir = L'<';  // 朝西 (5PI/4 ~ 7PI/4)

        // ---------------------------------------------------------------------
        // 2.11 绘制左上角无损全量 2D 小地图 (32 列 x 30 行)
        // ---------------------------------------------------------------------
        for (int ny = 0; ny < nMapHidth; ny++)
        {
            for (int nx = 0; nx < nMapWidth; nx++)
            {
                if (nx == (int)fPlayerX && ny == (int)fPlayerY)
                {
                    // 绘制玩家图标与方向箭头（黄色高亮）
                    Draw(nMinimapX + nx, nMinimapY + ny, cPlayerDir, FG_YELLOW | BG_BLACK);
                }
                else
                {
                    wchar_t cTile = map[ny * nMapWidth + nx];
                    wchar_t cGlyph = (cTile == L'#') ? L'X' : L'.';
                    short nColor = (cTile == L'#') ? (FG_GREEN | BG_BLACK) : (FG_DARK_GREEN | BG_BLACK);

                    Draw(nMinimapX + nx, nMinimapY + ny, cGlyph, nColor);
                }
            }
        }

        return true; // 返回 true 保持游戏主循环持续运行
    }

private:
    // -------------------------------------------------------------------------
    // 3. 玩家出生状态与私有成员变量
    // -------------------------------------------------------------------------
    // 玩家开局出生在第 2 行主干走廊 (3.0, 2.0)，面向东方 (1.57rad)，面前是长达 27 格的广阔长廊
    float fPlayerX = 3.0f;   // 初始玩家坐标 X
    float fPlayerY = 2.0f;   // 初始玩家坐标 Y
    float fPlayerA = 1.5708f; // 初始视角朝向（弧度，1.57 = 90度朝东）
    wstring map;             // 保存地图字符串

    int nMapWidth = 32;      // 地图列数
    int nMapHidth = 30;      // 地图行数

    float fFOV = 3.14159f / 4.0f; // 视场角 (45度)
    float fDepth = 48.0f;         // 极限渲染距离
};

// =============================================================================
// 4. 主程序入口函数 (main)
// =============================================================================
int main()
{
    OneLoneCoder_UltimateFPS game;
    // 构建标准的 160 列 x 60 行控制台屏幕，每个字符点大小为 8x12 像素
    game.ConstructConsole(160, 60, 8, 12);
    game.Start(); // 启动引擎并循环

    return 0;
}