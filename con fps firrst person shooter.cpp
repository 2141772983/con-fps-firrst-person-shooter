/*
	OneLoneCoder.com - 升级版命令行第一人称视角射击游戏 (FPS) 引擎
	"Bricks and Lamps people, bricks and lamps..." - @Javidx9

	【代码功能与原理详解】
	1. 核心渲染原理：基于 DDA 射线追踪算法 (Raycasting)，类似经典游戏《德军总部3D》(Wolfenstein 3D)。
	2. 3D 空间投射：将 2D 地图投影为 3D 墙面，计算距离并进行高度缩放与纹理采样。
	3. 3D 物体精灵 (Sprites)：实现物体（灯泡、火球）的视角投影、深度裁剪 (Z-Buffer)。
	4. 容错加载：若无外部 .spr 贴图文件，会自动运行内置的程序化纹理生成算法 (Procedural Fallback)。
*/

#include <iostream>
#include <string>
#include <algorithm>
using namespace std;

// 引入控制台游戏引擎头文件（封装了 Win32 API 双缓冲区控制台绘图）
#include "olcConsoleGameEngine.h"

// 继承 olcConsoleGameEngine 类，实现具体的 FPS 游戏逻辑
class OneLoneCoder_UltimateFPS : public olcConsoleGameEngine
{
public:
	OneLoneCoder_UltimateFPS()
	{
		// 设置控制台窗口标题
		m_sAppName = L"Ultimate First Person Shooter (Up/Down Arrow: Adjust Pitch)";
	}

private:
	// ==================== 1. 游戏地图与世界参数 ====================
	int nMapWidth = 32;				// 地图宽度（列数）
	int nMapHeight = 32;			// 地图高度（行数）

	// ==================== 2. 玩家/摄像机参数 ====================
	float fPlayerX = 14.7f;			// 玩家初始 X 坐标（列）
	float fPlayerY = 8.0f;			// 玩家初始 Y 坐标（行）
	float fPlayerA = -3.14159f / 2.0f; // 玩家初始朝向角度（弧度制，默认朝上/朝北）
	float fPlayerPitch = 0.0f;		// 摄像机上下俯仰角偏移（可通过上下方向键调节）
	float fFOV = 3.14159f / 4.0f;	// 摄像机视场角 (Field of View)，默认 45 度 (PI/4)
	float fDepth = 16.0f;			// 最远渲染视距 (Maximum rendering distance)
	float fSpeed = 5.0f;			// 玩家移动速度

	wstring map;					// 地图字符串存储数组 (32x32 = 1024字符)

	// ==================== 3. 纹理与深度缓冲区 ====================
	olcSprite* spriteWall = nullptr;	// 墙体贴图指针
	olcSprite* spriteLamp = nullptr;	// 路灯/灯泡贴图指针
	olcSprite* spriteFireBall = nullptr;// 火球/子弹贴图指针

	float* fDepthBuffer = nullptr;		// 深度缓冲区 (Z-Buffer)，记录每一列墙壁的距离，用于物体遮挡计算

	// ==================== 4. 动态游戏物体结构体 ====================
	struct sObject
	{
		float x;			// 世界坐标 X
		float y;			// 世界坐标 Y
		float vx;			// X 轴移动速度向量
		float vy;			// Y 轴移动速度向量
		bool bRemove;		// 移除标记（击中墙壁或超出范围时置为 true）
		olcSprite* sprite;	// 该物体对应的精灵贴图
	};

	list<sObject> listObjects; // 游戏内部所有活动物体列表（灯泡、火球等）

protected:
	// ==================== 5. 游戏初始化函数 (OnUserCreate) ====================
	virtual bool OnUserCreate()
	{
		// 定义 32x32 的迷宫地图，'#' 表示墙壁，'.' 表示空地
		map += L"#########.......#########.......";
		map += L"#...............#...............";
		map += L"#.......#########.......########";
		map += L"#..............##..............#";
		map += L"#......##......##......##......#";
		map += L"#......##..............##......#";
		map += L"#..............##..............#";
		map += L"###............####............#";
		map += L"##.............###.............#";
		map += L"#............####............###";
		map += L"#..............................#";
		map += L"#..............##..............#";
		map += L"#..............##..............#";
		map += L"#...........#####...........####";
		map += L"#..............................#";
		map += L"###..####....########....#######";
		map += L"####.####.......######..........";
		map += L"#...............#...............";
		map += L"#.......#########.......##..####";
		map += L"#..............##..............#";
		map += L"#......##......##.......#......#";
		map += L"#......##......##......##......#";
		map += L"#..............##..............#";
		map += L"###............####............#";
		map += L"##.............###.............#";
		map += L"#............####............###";
		map += L"#..............................#";
		map += L"#..............................#";
		map += L"#..............##..............#";
		map += L"#...........##..............####";
		map += L"#..............##..............#";
		map += L"################################";

		// 内部 Lambda 闭包：智能加载外部 .spr 文件，如果文件缺失则自动生成程序化备用纹理 (Procedural Fallback)
		auto loadOrCreateWall = [](wstring filename) {
			// 先尝试从 FPSSprites 目录加载
			olcSprite* s = new olcSprite(L"FPSSprites/" + filename);
			if (s->nWidth == 0 || s->nHeight == 0) {
				delete s;
				// 尝试直接从当前工程根目录加载
				s = new olcSprite(filename);
			}
			// 若加载仍失败，自动手绘生成 16x16 砖墙图案
			if (s->nWidth == 0 || s->nHeight == 0) {
				delete s;
				s = new olcSprite(16, 16);
				for (int x = 0; x < 16; x++) {
					for (int y = 0; y < 16; y++) {
						// 绘制砖缝线
						if (x == 0 || x == 15 || y == 0 || y == 7 || y == 15 || (y < 7 && x == 8) || (y > 7 && x == 4)) {
							s->SetGlyph(x, y, PIXEL_SOLID);
							s->SetColour(x, y, FG_DARK_GREY);
						} else {
							// 砖块填充
							s->SetGlyph(x, y, PIXEL_THREEQUARTERS);
							s->SetColour(x, y, FG_GREY);
						}
					}
				}
			}
			return s;
		};

		auto loadOrCreateLamp = [](wstring filename) {
			olcSprite* s = new olcSprite(L"FPSSprites/" + filename);
			if (s->nWidth == 0 || s->nHeight == 0) {
				delete s;
				s = new olcSprite(filename);
			}
			// 加载失败时生成默认路灯贴图
			if (s->nWidth == 0 || s->nHeight == 0) {
				delete s;
				s = new olcSprite(8, 8);
				for (int x = 0; x < 8; x++) {
					for (int y = 0; y < 8; y++) {
						if ((x >= 2 && x <= 5) && (y >= 1 && y <= 4)) {
							s->SetGlyph(x, y, L'O');
							s->SetColour(x, y, FG_YELLOW);
						} else if (x == 3 || x == 4) {
							s->SetGlyph(x, y, L'|');
							s->SetColour(x, y, FG_WHITE);
						} else {
							s->SetGlyph(x, y, L' ');
							s->SetColour(x, y, FG_BLACK);
						}
					}
				}
			}
			return s;
		};

		auto loadOrCreateFireBall = [](wstring filename) {
			olcSprite* s = new olcSprite(L"FPSSprites/" + filename);
			if (s->nWidth == 0 || s->nHeight == 0) {
				delete s;
				s = new olcSprite(filename);
			}
			// 加载失败时生成默认火球贴图
			if (s->nWidth == 0 || s->nHeight == 0) {
				delete s;
				s = new olcSprite(8, 8);
				for (int x = 0; x < 8; x++) {
					for (int y = 0; y < 8; y++) {
						if ((x >= 2 && x <= 5) && (y >= 2 && y <= 5)) {
							s->SetGlyph(x, y, L'*');
							s->SetColour(x, y, FG_RED);
						} else {
							s->SetGlyph(x, y, L' ');
							s->SetColour(x, y, FG_BLACK);
						}
					}
				}
			}
			return s;
		};

		// 加载墙壁、路灯和子弹火球贴图
		spriteWall = loadOrCreateWall(L"fps_wall1.spr");
		spriteLamp = loadOrCreateLamp(L"fps_lamp1.spr");
		spriteFireBall = loadOrCreateFireBall(L"fps_fireball1.spr");

		// 根据屏幕列数动态创建深度缓冲区数组
		fDepthBuffer = new float[ScreenWidth()];

		// 初始在地图中放置三个路灯对象
		listObjects = {
			{ 8.5f, 8.5f, 0.0f, 0.0f, false, spriteLamp },
			{ 7.5f, 7.5f, 0.0f, 0.0f, false, spriteLamp },
			{ 10.5f, 3.5f, 0.0f, 0.0f, false, spriteLamp },
		};
		return true;
	}

	// ==================== 6. 游戏帧更新与渲染主循环 (OnUserUpdate) ====================
	virtual bool OnUserUpdate(float fElapsedTime)
	{
		// ------------------ 6.1 输入处理：视角旋转 ------------------
		// 按 A 键：逆时针旋转视角
		if (m_keys[L'A'].bHeld)
			fPlayerA -= (fSpeed * 0.75f) * fElapsedTime;

		// 按 D 键：顺时针旋转视角
		if (m_keys[L'D'].bHeld)
			fPlayerA += (fSpeed * 0.75f) * fElapsedTime;

		// ------------------ 6.2 输入处理：摄像机上下俯仰角调节 ------------------
		// 按 Down 下方向键：降低视角（向仰视调整）
		if (m_keys[VK_DOWN].bHeld)
			fPlayerPitch += 30.0f * fElapsedTime;

		// 按 Up 上方向键：抬高视角（向俯视调整）
		if (m_keys[VK_UP].bHeld)
			fPlayerPitch -= 30.0f * fElapsedTime;

		// ------------------ 6.3 输入处理：移动与碰撞检测 ------------------
		// 按 W 键：向前移动
		if (m_keys[L'W'].bHeld)
		{
			fPlayerX += sinf(fPlayerA) * fSpeed * fElapsedTime;
			fPlayerY += cosf(fPlayerA) * fSpeed * fElapsedTime;
			// 简易碰撞检测：如果新位置处于墙壁 '#' 内，则回撤移动
			if (map.c_str()[(int)fPlayerY * nMapWidth + (int)fPlayerX] == '#')
			{
				fPlayerX -= sinf(fPlayerA) * fSpeed * fElapsedTime;
				fPlayerY -= cosf(fPlayerA) * fSpeed * fElapsedTime;
			}
		}

		// 按 S 键：向后移动
		if (m_keys[L'S'].bHeld)
		{
			fPlayerX -= sinf(fPlayerA) * fSpeed * fElapsedTime;
			fPlayerY -= cosf(fPlayerA) * fSpeed * fElapsedTime;
			if (map.c_str()[(int)fPlayerY * nMapWidth + (int)fPlayerX] == '#')
			{
				fPlayerX += sinf(fPlayerA) * fSpeed * fElapsedTime;
				fPlayerY += cosf(fPlayerA) * fSpeed * fElapsedTime;
			}
		}

		// 按 E 键：向右平移 (Strafe Right)
		if (m_keys[L'E'].bHeld)
		{
			fPlayerX += cosf(fPlayerA) * fSpeed * fElapsedTime;
			fPlayerY -= sinf(fPlayerA) * fSpeed * fElapsedTime;
			if (map.c_str()[(int)fPlayerY * nMapWidth + (int)fPlayerX] == '#')
			{
				fPlayerX -= cosf(fPlayerA) * fSpeed * fElapsedTime;
				fPlayerY += sinf(fPlayerA) * fSpeed * fElapsedTime;
			}
		}

		// 按 Q 键：向左平移 (Strafe Left)
		if (m_keys[L'Q'].bHeld)
		{
			fPlayerX -= cosf(fPlayerA) * fSpeed * fElapsedTime;
			fPlayerY += sinf(fPlayerA) * fSpeed * fElapsedTime;
			if (map.c_str()[(int)fPlayerY * nMapWidth + (int)fPlayerX] == '#')
			{
				fPlayerX += cosf(fPlayerA) * fSpeed * fElapsedTime;
				fPlayerY -= sinf(fPlayerA) * fSpeed * fElapsedTime;
			}
		}

		// ------------------ 6.4 输入处理：发射火球子弹 ------------------
		if (m_keys[VK_SPACE].bReleased)
		{
			sObject o;
			o.x = fPlayerX;
			o.y = fPlayerY;
			// 增加微小的随机噪声实现弹道散射效果
			float fNoise = (((float)rand() / (float)RAND_MAX) - 0.5f) * 0.1f;
			o.vx = sinf(fPlayerA + fNoise) * 8.0f;
			o.vy = cosf(fPlayerA + fNoise) * 8.0f;
			o.sprite = spriteFireBall;
			o.bRemove = false;
			listObjects.push_back(o);
		}

		// ------------------ 6.5 核心渲染：逐列射线追踪 3D 墙面 ------------------
		for (int x = 0; x < ScreenWidth(); x++)
		{
			// 计算当前列 (x) 对应的射线在世界坐标系中的辐射角度
			float fRayAngle = (fPlayerA - fFOV / 2.0f) + ((float)x / (float)ScreenWidth()) * fFOV;

			float fStepSize = 0.01f;	  // 射线步进检测长度 (值越小精度越高但越耗 CPU)
			float fDistanceToWall = 0.0f; // 当前射线到墙壁的距离

			bool bHitWall = false;		  // 是否撞墙标记

			float fEyeX = sinf(fRayAngle); // 射线方向单位向量 X
			float fEyeY = cosf(fRayAngle); // 射线方向单位向量 Y

			float fSampleX = 0.0f;        // 墙体纹理的横向采样坐标 U (0.0~1.0)

			// 步进发射射线检测碰撞
			while (!bHitWall && fDistanceToWall < fDepth)
			{
				fDistanceToWall += fStepSize;
				int nTestX = (int)(fPlayerX + fEyeX * fDistanceToWall);
				int nTestY = (int)(fPlayerY + fEyeY * fDistanceToWall);

				// 检查射线是否超出地图边界
				if (nTestX < 0 || nTestX >= nMapWidth || nTestY < 0 || nTestY >= nMapHeight)
				{
					bHitWall = true;
					fDistanceToWall = fDepth; // 超出边界按最大视距处理
				}
				else
				{
					// 判定射线落点是否为墙壁方块 '#'
					if (map.c_str()[nTestY * nMapWidth + nTestX] == '#')
					{
						bHitWall = true;

						// --------- 墙面纹理 U 坐标精准采样计算 ---------
						// 计算墙体中心点与碰撞点的相对角度，确定击中墙体的哪个侧面 (东/西/南/北)
						float fBlockMidX = (float)nTestX + 0.5f;
						float fBlockMidY = (float)nTestY + 0.5f;

						float fTestPointX = fPlayerX + fEyeX * fDistanceToWall;
						float fTestPointY = fPlayerY + fEyeY * fDistanceToWall;

						float fTestAngle = atan2f((fTestPointY - fBlockMidY), (fTestPointX - fBlockMidX));

						// 根据撞击侧面获取相对应的横向采样百分比 (0.0f ~ 1.0f)
						if (fTestAngle >= -3.14159f * 0.25f && fTestAngle < 3.14159f * 0.25f)
							fSampleX = fTestPointY - (float)nTestY;
						if (fTestAngle >= 3.14159f * 0.25f && fTestAngle < 3.14159f * 0.75f)
							fSampleX = fTestPointX - (float)nTestX;
						if (fTestAngle < -3.14159f * 0.25f && fTestAngle >= -3.14159f * 0.75f)
							fSampleX = fTestPointX - (float)nTestX;
						if (fTestAngle >= 3.14159f * 0.75f || fTestAngle < -3.14159f * 0.75f)
							fSampleX = fTestPointY - (float)nTestY;
					}
				}
			}

			// --------- 根据近大远小原理计算墙顶 (Ceiling) 与墙底 (Floor) 屏幕行号 ---------
			float fHorizon = (float)(ScreenHeight() / 2.0f) + fPlayerPitch;
			int nCeiling = (int)(fHorizon - (float)ScreenHeight() / fDistanceToWall);
			int nFloor = (int)(fHorizon + (float)ScreenHeight() / fDistanceToWall);

			// 更新该列的深度缓冲区，以便后续动态物体遮挡比对
			fDepthBuffer[x] = fDistanceToWall;

			// ------------------ 6.6 绘制当前列的逐像素色彩 ------------------
			for (int y = 0; y < ScreenHeight(); y++)
			{
				if (y <= nCeiling)
				{
					// 天空部分：绘制天蓝色
					Draw(x, y, PIXEL_SOLID, FG_DARK_CYAN);
				}
				else if (y > nCeiling && y <= nFloor)
				{
					// 墙壁部分
					if (fDistanceToWall < fDepth)
					{
						// 计算墙壁纵向纹理采样坐标 V (0.0~1.0)
						float fSampleY = ((float)y - (float)nCeiling) / ((float)nFloor - (float)nCeiling);
						
						// 从墙体精灵中采样像素字符与颜色
						wchar_t glyph = spriteWall->SampleGlyph(fSampleX, fSampleY);
						short colour = spriteWall->SampleColour(fSampleX, fSampleY);
						Draw(x, y, glyph, colour);
					}
					else
					{
						// 超出最大渲染距离时显示为远景暗灰色
						Draw(x, y, PIXEL_SOLID, FG_DARK_GREY);
					}
				}
				else
				{
					// 地面部分：绘制暗绿色
					Draw(x, y, PIXEL_SOLID, FG_DARK_GREEN);
				}
			}
		}

		// ------------------ 6.7 渲染 3D 动态物体精灵 (Sprites) ------------------
		for (auto& object : listObjects)
		{
			// 更新物体物理位置
			object.x += object.vx * fElapsedTime;
			object.y += object.vy * fElapsedTime;

			// 若物体移动撞墙，标记待删除
			if (map.c_str()[(int)object.y * nMapWidth + (int)object.x] == '#')
				object.bRemove = true;

			// 计算物体到玩家的距离向量
			float fVecX = object.x - fPlayerX;
			float fVecY = object.y - fPlayerY;
			float fDistanceFromPlayer = sqrtf(fVecX * fVecX + fVecY * fVecY);

			// 计算玩家当前朝向单位向量
			float fEyeX = sinf(fPlayerA);
			float fEyeY = cosf(fPlayerA);

			// 计算物体与玩家视线夹角，判断是否处于 FOV 视野范围内
			float fObjectAngle = atan2f(fEyeY, fEyeX) - atan2f(fVecY, fVecX);
			if (fObjectAngle < -3.14159f)
				fObjectAngle += 2.0f * 3.14159f;
			if (fObjectAngle > 3.14159f)
				fObjectAngle -= 2.0f * 3.14159f;

			bool bInPlayerFOV = fabs(fObjectAngle) < fFOV / 2.0f;

			// 在玩家视场内且距离有效时进行 3D 投影绘制
			if (bInPlayerFOV && fDistanceFromPlayer >= 0.5f && fDistanceFromPlayer < fDepth && !object.bRemove)
			{
				float fHorizon = (float)(ScreenHeight() / 2.0f) + fPlayerPitch;
				float fObjectCeiling = fHorizon - (float)ScreenHeight() / fDistanceFromPlayer;
				float fObjectFloor = fHorizon + (float)ScreenHeight() / fDistanceFromPlayer;
				float fObjectHeight = fObjectFloor - fObjectCeiling;
				float fObjectAspectRatio = (float)object.sprite->nHeight / (float)object.sprite->nWidth;
				float fObjectWidth = fObjectHeight / fObjectAspectRatio;
				
				// 计算物体在屏幕上的中心列号 X
				float fMiddleOfObject = (0.5f * (fObjectAngle / (fFOV / 2.0f)) + 0.5f) * (float)ScreenWidth();

				// 遍历绘制物体精灵像素
				for (float lx = 0; lx < fObjectWidth; lx++)
				{
					for (float ly = 0; ly < fObjectHeight; ly++)
					{
						float fSampleX = lx / fObjectWidth;
						float fSampleY = ly / fObjectHeight;
						wchar_t c = object.sprite->SampleGlyph(fSampleX, fSampleY);
						int nObjectColumn = (int)(fMiddleOfObject + lx - (fObjectWidth / 2.0f));
						
						if (nObjectColumn >= 0 && nObjectColumn < ScreenWidth())
						{
							// 透明度检查 (c != ' ') + 深度缓冲区遮挡测试 (距离近于墙壁才绘制)
							if (c != L' ' && fDepthBuffer[nObjectColumn] >= fDistanceFromPlayer)
							{
								Draw(nObjectColumn, (int)(fObjectCeiling + ly), c, object.sprite->SampleColour(fSampleX, fSampleY));
								fDepthBuffer[nObjectColumn] = fDistanceFromPlayer; // 更新深度
							}
						}
					}
				}
			}
		}

		// 移除列表中标死/已销毁的物体
		listObjects.remove_if([](sObject& o) { return o.bRemove; });

		// ------------------ 6.8 绘制左上角 2D 俯视小地图 ------------------
		for (int nx = 0; nx < nMapWidth; nx++)
			for (int ny = 0; ny < nMapHeight; ny++)
				Draw(nx + 1, ny + 1, map[ny * nMapWidth + nx], FG_WHITE);
		// 用红色 'P' 字符标记玩家当前位置
		Draw(1 + (int)fPlayerX, 1 + (int)fPlayerY, L'P', FG_RED);

		return true; // 返回 true 保持游戏运行
	}

};

// ==================== 7. 主程序入口函数 (main) ====================
int main()
{
	OneLoneCoder_UltimateFPS game;
	
	// 初始化控制台大小 (宽160, 高100, 字体8x8)
	if (!game.ConstructConsole(160, 100, 8, 8))
	{
		// 备用小分辨率兼容方案
		game.ConstructConsole(120, 60, 8, 12);
	}
	
	// 启动引擎游戏循环 Thread
	game.Start();
	return 0;
}