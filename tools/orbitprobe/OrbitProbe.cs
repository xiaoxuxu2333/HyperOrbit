using System;
using System.Collections;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Text;
using System.Threading;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.SceneManagement;

public static class Startup
{
    public static void Load()
    {
        GameObject go = new GameObject("OrbitProbe");
        UnityEngine.Object.DontDestroyOnLoad(go);
        go.AddComponent<Probe>();
    }
}

// 原版真值探针 v3：全自动（进编辑器 -> 开谱 -> 选起播砖 -> 自动播放 -> 定时截图 -> 退出）
public class Probe : MonoBehaviour
{
    const string LOGPATH = @"D:\HyperOrbit\tools\orbitprobe\orbitprobe.log";
    const string CFGPATH = @"D:\HyperOrbit\tools\orbitprobe\cfg.txt";

    static List<double> shots = new List<double>();
    static string outdir = @"D:\HyperOrbit\temp\orbit_shots";
    static List<string> ablate = new List<string>();
    static string chart = "";
    static double startTime = 0.0;
    static bool uiDump = false;
    static bool uiDumped = false;
    // 倒计时真值：song_t<0 时 -Shots 抓不到帧（只爱 hasSongStarted 之后），
    // 所以单独一条路径：盯 txtCountdown 的 text，每换一个新字符串就抓一张 pre_<text>.png
    static bool preCap = false;
    // 手打模式（RDC.auto=false + floor0 + checkpointNum=0）：scnGame.cs:1629 的
    // forceNoCountdown = (RDC.auto && seqID==0)，auto 一开就不进 Countdown 状态，所以抓倒计时必须手打
    static bool manualPlay = false;
    // 行星死亡即退出：这台机器上没有 0Harmony（游戏 Managed 里没有 Harmony DLL），
    // 所以不挂 Harmony patch，改成每帧轮询 scrController.state == States.Fail/Fail2（延迟 ≤1 帧）
    static bool failQuit = false;
    static bool failQuitStarted = false;
    static HashSet<string> preSeen = new HashSet<string>();
    static bool nohud = true;
    // 6.363：setprop 实验面（黑盒定位 CB 槽语义；FrameDriver 每帧重申）
    internal static readonly System.Collections.Generic.List<string[]> SetProps = new System.Collections.Generic.List<string[]>();

    // 7.0：settex —— 把合成贴图塞进材质，用来「读出」uv 映射（网格/斜坡），不改游戏逻辑
    internal static readonly System.Collections.Generic.List<string[]> SetTexes = new System.Collections.Generic.List<string[]>();
    static readonly System.Collections.Generic.Dictionary<string, Texture2D> texCache = new System.Collections.Generic.Dictionary<string, Texture2D>();
    static readonly System.Collections.Generic.List<Material> texMats = new System.Collections.Generic.List<Material>();
    static double nextTexScan = 0.0;

    // 6.363：setprop 应用侧（Probe 静态；Probe.Update 与 FrameDriver.Update 都会调）
    static System.Collections.Generic.List<Material> propMats = new System.Collections.Generic.List<Material>();
    static double nextPropScan = 0.0;
    static bool propEntryLogged = false;
    static bool propLogged = false;

    internal static readonly System.Collections.Generic.List<string[]> SetFields = new System.Collections.Generic.List<string[]>();
    static System.Collections.Generic.List<MonoBehaviour> fieldComps = new System.Collections.Generic.List<MonoBehaviour>();
    static System.Collections.Generic.List<System.Reflection.FieldInfo> fieldInfos = new System.Collections.Generic.List<System.Reflection.FieldInfo>();
    static double nextFieldScan = 0.0;
    static string fieldScanFrag = "";
    static bool fieldLogged = false;

    internal static void ApplySetFields()
    {
        if (SetFields.Count == 0) return;
        double now = Time.realtimeSinceStartup;
        if (fieldScanFrag != SetFields[0][0] || now > nextFieldScan)
        {
            nextFieldScan = now + 0.5;
            fieldScanFrag = SetFields[0][0];
            fieldComps.Clear(); fieldInfos.Clear();
            UnityEngine.Object[] cs = Resources.FindObjectsOfTypeAll(typeof(MonoBehaviour));
            for (int i = 0; i < cs.Length; i++)
            {
                MonoBehaviour mb = cs[i] as MonoBehaviour;
                if (mb == null) continue;
                Type ty = mb.GetType();
                if (ty.Name.IndexOf(fieldScanFrag, StringComparison.OrdinalIgnoreCase) < 0) continue;
                System.Reflection.FieldInfo f = ty.GetField(SetFields[0][1],
                    System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance);
                if (f == null || f.FieldType != typeof(float)) continue;
                fieldComps.Add(mb); fieldInfos.Add(f);
            }
            Log("SETFIELD scan " + fieldScanFrag + "." + SetFields[0][1] + " comps=" + fieldComps.Count);
        }
        for (int k2 = 0; k2 < SetFields.Count; k2++)
        {
            string[] sf = SetFields[k2];
            float val = float.Parse(sf[2], CultureInfo.InvariantCulture);
            for (int c = 0; c < fieldComps.Count; c++)
            {
                MonoBehaviour mb = fieldComps[c];
                if (mb == null) continue;
                Type ty = mb.GetType();
                System.Reflection.FieldInfo f = ty.GetField(sf[1],
                    System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance);
                if (f == null || f.FieldType != typeof(float)) continue;
                try { f.SetValue(mb, val); } catch { }
            }
            if (!fieldLogged && fieldComps.Count > 0)
            {
                fieldLogged = true;
                string back = "?";
                try { back = ((float)fieldInfos[0].GetValue(fieldComps[0])).ToString("F4", CultureInfo.InvariantCulture); } catch { back = "read-fail"; }
                Log("SETFIELD apply " + sf[0] + " " + sf[1] + "=" + sf[2] + " comps=" + fieldComps.Count + " back=" + back);
            }
        }
    }

    internal static void ApplySetProps()
    {
        if (!propEntryLogged) { propEntryLogged = true; Log("SETPROP entry n=" + SetProps.Count); }
        ApplySetFields();
        if (SetProps.Count == 0) return;
        double now = Time.realtimeSinceStartup;
        if (now > nextPropScan)
        {
            nextPropScan = now + 0.5;
            propMats.Clear();
            UnityEngine.Object[] ms = Resources.FindObjectsOfTypeAll(typeof(Material));
            for (int i = 0; i < ms.Length; i++)
            {
                Material mm = ms[i] as Material;
                if (mm != null && mm.shader != null) propMats.Add(mm);
            }
            Log("SETPROP scan mats=" + propMats.Count);
        }
        for (int i = 0; i < SetProps.Count; i++)
        {
            string[] sp = SetProps[i];
            float val = float.Parse(sp[2], CultureInfo.InvariantCulture);
            int hit = 0;
            string back = "?";
            for (int j = 0; j < propMats.Count; j++)
            {
                Material mm = propMats[j];
                if (mm == null || mm.shader == null) continue;
                if (mm.shader.name.IndexOf(sp[0], StringComparison.OrdinalIgnoreCase) < 0) continue;
                try { mm.SetFloat(sp[1], val); hit++; } catch { }
                if (back == "?" && hit == 1)
                {
                    try { back = mm.GetFloat(sp[1]).ToString("F5", CultureInfo.InvariantCulture); }
                    catch (Exception ge) { back = "readback-fail:" + ge.Message; }
                }
            }
            if (!propLogged) { Log("SETPROP apply frag=" + sp[0] + " " + sp[1] + "=" + sp[2] + " mats=" + hit + " back=" + back); propLogged = true; }
        }
    }
    static Texture2D MakeProbeTex(string mode)
    {
        Texture2D cached;
        if (texCache.TryGetValue(mode, out cached) && cached != null) return cached;
        int S = 256;
        Texture2D t = new Texture2D(S, S, TextureFormat.RGBA32, false, true);
        Color[] px = new Color[S * S];
        for (int y = 0; y < S; y++)
        {
            for (int x = 0; x < S; x++)
            {
                float r = 0.06f, g = 0.06f, bl = 0.06f;
                if (mode == "grid") { if (x % 32 == 0 || y % 32 == 0) { r = g = bl = 1f; } }
                else if (mode == "grid8") { if (x % 8 == 0 || y % 8 == 0) { r = g = bl = 1f; } }
                else if (mode == "uramp") { r = x / (float)(S - 1); g = 0.5f; bl = 0.5f; }
                else if (mode == "vramp") { g = y / (float)(S - 1); r = 0.5f; bl = 0.5f; }
                px[y * S + x] = new Color(r, g, bl, 1f);
            }
        }
        t.SetPixels(px);
        t.wrapMode = TextureWrapMode.Repeat;
        t.filterMode = FilterMode.Bilinear;
        t.anisoLevel = 0;
        t.Apply(true, true);
        texCache[mode] = t;
        Log("SETTEX built " + mode + " " + S + "x" + S);
        return t;
    }

    internal static void ApplySetTex()
    {
        if (SetTexes.Count == 0) return;
        double now = Time.realtimeSinceStartup;
        if (now > nextTexScan)
        {
            nextTexScan = now + 0.5;
            texMats.Clear();
            UnityEngine.Object[] ms = Resources.FindObjectsOfTypeAll(typeof(Material));
            for (int i = 0; i < ms.Length; i++)
            {
                Material mm = ms[i] as Material;
                if (mm != null && mm.shader != null) texMats.Add(mm);
            }
            Log("SETTEX scan mats=" + texMats.Count);
        }
        for (int i = 0; i < SetTexes.Count; i++)
        {
            string[] st = SetTexes[i];
            Texture2D tex = MakeProbeTex(st[2]);
            int hit = 0;
            for (int j = 0; j < texMats.Count; j++)
            {
                Material mm = texMats[j];
                if (mm == null || mm.shader == null) continue;
                if (mm.shader.name.IndexOf(st[0], StringComparison.OrdinalIgnoreCase) < 0) continue;
                if (!mm.HasProperty(st[1])) continue;
                try { mm.SetTexture(st[1], tex); hit++; } catch { }
            }
            if (!texLogged) { texLogged = true; Log("SETTEX apply " + st[0] + " " + st[1] + "=" + st[2] + " mats=" + hit); }
        }
    }

    static bool texLogged = false;

    bool loggedHudNames = false;
    static bool autoRun = false;
    static bool dumpdeco = true;
    static bool dumpall = false;
    static bool dumpbg = false;
    static bool killBg = false;
    static int killBgCount = 0;
    static bool killFlash = false;
    static bool killQuad = false;
    static bool dumpFloor = false;
    static bool dumpFx = false;      // 6.544：一次性 dump 每砖 plusEffects（MoveTrack 的 start/end/positionUsed/…）
    static bool dumpFxDone = false;
    static int dumpFxAttempts = 0;
    static bool dumpMesh = false;   // 折角真值：逐砖 dump FloorMesh 字段 + 网格顶点
    static bool dumpUv = false;     // 6.470：随 meshdump 一起把每顶点 uv/uv2 打出来
    static bool dumpUvOff = false;  // 6.483：dump 每块砖的 _UV2Offset（原版逐砖随机 uv 相位）
    static bool dumpMat = false;    // 6.471：材质真值（_UV2Offset/_Inset/_FlashColor/队列）
    static float killBig = -1f;
    static bool killBigDumpOnly = false;
    static readonly HashSet<string> killBigLogged = new HashSet<string>();
    static readonly List<string> killObj = new List<string>();
    static readonly List<string> offComp = new List<string>();
    static List<GameObject> killObjCache = null;
    static List<Behaviour> offCompCache = null;
    static readonly HashSet<string> killObjLogged = new HashSet<string>();
    static bool ablateAny = false;
    // paintcov：覆盖百分比阈值（-1 = 关闭）。配合 paint=1/0 对「覆盖 ≥ 阈值」的全屏级 SpriteRenderer 批量涂色或关闭
    static float paintCov = -1f;
    // 6.268：消融/涂色只在 [abfrom, abto] 这段 songposition 里执行（默认不限）。
    //   否则 paint 每帧重涂 350 个精灵，帧率掉到 3 fps，探针还没跑到 86 s 就超时了。
    static double abFrom = -1.0, abTo = -1.0;
    // probe=x,y：屏幕坐标探针（-1 = 关闭）
    static float probeX = -1f, probeY = -1f;
    static double probeT = -1.0;            // 只在 vNow 命中该时刻的那一帧导出探针（否则每帧刷文件，见 6.159）
    static bool probeDone = false;
    // probeidx=a:b：对「覆盖探针点」的渲染器按稳定序编号后，只处理 [a,b] 这一段（-1 = 关闭）
    static int probeIdxMin = -1, probeIdxMax = -1;
    static List<SpriteRenderer> hitsP = new List<SpriteRenderer>();
    static bool noFilter = false;
    // delfilter：只关掉名字包含该子串的那一个滤镜（区分大小写不敏感），用于单滤镜归因
    static string delFilter = "";
    // orderdump：按顺序列出相机上的组件（顺序 = OnRenderImage 执行顺序），用于定 Glow/Bloom/ARCADE 的链路先后
    static bool orderDump = false;
    static int orderDumpN = 0;
    // 6.359：texdump=1 时把材质上可读的 Texture2D 像素落成 raw（Rain/Blizzard 的 _MainTex2 噪点/雪花）
    static bool texDump = true;
    static bool killAll = false;
    static bool killMesh = false;   // 6.184：只关 MeshRenderer
    static bool meshList = false;   // 6.184b：打印 MeshRenderer 名直方图
    static List<string> meshFilter = new List<string>();   // 6.184b：只关名字含这些子串的 MeshRenderer
    // noplanet：关掉行星本体/外发光/拖尾粒子（对拍时排除行星，只看砖与装饰层）
    static bool noPlanet = true;   // 2026-12-12：对拍基准默认隐藏行星/外发光/拖尾（cfg 里 noplanet=0 可恢复）
    static List<int> ablateSo = new List<int>();
    static List<string> hideTex = new List<string>();   // 6.151：按 sprite.texture.name 子串隐藏（唯一可靠的「谁画的」判据）
    // 6.183：按 sortingLayer 名整层关（Bg / Default …）。probe 的覆盖率因相机背后对象发散而不可信，
    //   唯一可靠的归因办法是把 1006 个装饰按层一刀切两半，再逐层二分。
    static List<string> ablateLayer = new List<string>();
    // 6.152 真渲染（帧步进）：把游戏时钟改成「帧号/fps」，配合 Time.captureFramerate 做确定性逐帧渲染
    static int rFps = 0;
    static bool rServe = false;      // 常驻模式：渲染完一个窗口不退出，等请求文件追加下一行
    static string rReqFile = "";
    static string rListFile = "";
    public static bool phase2Played = false;

    public static void SwitchChart(string newChart, string newDir)
    {
        chart = newChart;
        outdir = newDir;
        phase2Played = false;
        didPlay = false;
        phase = 1;
        phaseTime = Time.realtimeSinceStartup;
        retries = 0;
        Log("SERVE SwitchChart -> chart=" + chart + " outdir=" + outdir);
    }

    public static void CleanupFilters()
    {
        try
        {
            scrCamera sc = scrCamera.instance;
            if (sc != null)
            {
                Camera[] cams = new Camera[] { sc.camobj, sc.BGcam };
                for (int i = 0; i < cams.Length; i++)
                {
                    if (cams[i] == null) continue;
                    MonoBehaviour[] mbs = cams[i].GetComponents<MonoBehaviour>();
                    for (int j = 0; j < mbs.Length; j++)
                    {
                        MonoBehaviour mb = mbs[j];
                        if (mb == null) continue;
                        string tn = mb.GetType().Name;
                        if (tn.StartsWith("CameraFilterPack_", StringComparison.Ordinal))
                        {
                            UnityEngine.Object.DestroyImmediate(mb);
                        }
                        else if (tn.StartsWith("CameraFilterPackLegacy_", StringComparison.Ordinal) || tn == "PolarScreen")
                        {
                            mb.enabled = false;
                        }
                    }
                }
            }
        }
        catch (Exception e) { Log("CleanupFilters cam err: " + e.Message); }

        try
        {
            ffxSetFilterAdvancedPlus.ResetVariables();
            string[] statFields = new string[] {
                "usedFilters", "modifiedFilters", "filterOriginalValues", "filterFieldTweens", "initializedFilters"
            };
            Type tAdv = typeof(ffxSetFilterAdvancedPlus);
            for (int i = 0; i < statFields.Length; i++)
            {
                System.Reflection.FieldInfo fi = tAdv.GetField(statFields[i],
                    System.Reflection.BindingFlags.Static | System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Public);
                if (fi != null)
                {
                    System.Collections.IDictionary dict = fi.GetValue(null) as System.Collections.IDictionary;
                    if (dict != null) dict.Clear();
                }
            }
        }
        catch (Exception e) { Log("CleanupFilters adv err: " + e.Message); }
    }
    static bool renderMode = false;   // 帧步进渲染时禁掉旧的 rec/shots 抓帧路径，避免两边抢帧
    static double rFrom = -1.0, rTo = -1.0;
    static bool rPrimed = false;
    static double rCoarse = 0.25;
    static double rPre = 1.0;      // 6.275：serve 随机跳转的预热秒数（先渲染 from-pre，只落 t>=from 的帧）
    static string rTcp = "";       // 6.275：常驻控制通道 "127.0.0.1:7777"
    static bool nobloom = false;
    // rottrace=1：逐帧把相机 rotZ / 位置 / ortho 写进 rottrace.csv，用来对齐运镜轨迹（单帧只能看相位）
    static bool rotTrace = false;
    static bool tileDump = false;
    static System.IO.StreamWriter rotW = null;
    static double rotTMin = 80.0, rotTMax = 88.0;
    static bool ablateExact = false;
    static bool paintMode = false;
    static float refWhite = 0f;      // 6.307：在相机下方钉一块纯白参照图元，判定「整条管线把白压到多少」
    static GameObject refWhiteGo = null;
    static bool dumpCamRT = false;   // 6.307：直接读 scrCamera 的 camRT（世界层离屏 RT），判定 0.70 压暗发生在 RT 内还是合成时
    static bool noPart = false;   // 6.269：关掉全部 ParticleSystemRenderer，判定灰场是不是粒子云
    static bool killDeco = false; // 关掉整类装饰（见 MatchAblate 上方 killdeco 段）
    static bool killGlow = false;   // 6.270：关掉砖块 topGlow/bottomGlow 发光层，判定灰场是不是砖块发光
    static bool killSprite = false; // 6.270：把全部 SpriteRenderer 的 enabled 置 false（每帧压），比 nosprite 的 alpha=0 更硬
    static bool noSprite = false;   // 6.269：把所有 SpriteRenderer 的 alpha 归零，判定整屏灰场是「精灵内容」还是「后处理」
    static bool exitAtEnd = true;
    static bool srgbEncode = true;
    static bool capturing = false;
    static bool rawFormat = false;
    // nodisk=1：只推进帧、不读像素不落文件。数据档（framedump）用得上——
    // 60fps 全谱 14800 帧 × 6 MB raw = 89 GB，磁盘根本放不下，而数据档要的是 CSV 不是像素。
    internal static bool NoDisk = false;
    internal static bool FastPipe = false;

    // 7.1 全量逐帧取证（framedump=1）：不绑定任何时间驱动方。
    // 判据只有一条——scrConductor.songposition_minusi 变了就落一组数据，
    // 所以同一份代码在「FrameDriver 定帧」「第三方渲染器的强制时钟」「实时播放」下语义一致，
    // 一次启动即可把整首谱面的砖/装饰/相机/滤镜逐帧取完，不必为每个采样点重启游戏。
    static bool frameDump = false;
    static int fdStride = 1;         // 降采样步长（60fps 源 -> 10fps 图上就是 6）
    static int fdTileHalf = 24;      // 逐帧砖窗口半宽（±N 砖）
    static int fdDecoStride = 1;     // 装饰落盘步长（装饰行 30 KB/帧，60fps 全量会吃掉磁盘；10fps 足够对拍）
    static int fdRows = 0;
    static int fdTick = 0;
    static double fdLastT = double.NaN;
    static bool sceneInv = false;    // sceneinv=1：首帧顺带导出全场景清单（谁画了什么）
    // 窗口/步长闸门：只收「捕获窗口内、且两次采样间隔恰为一帧」的样本。
    // 不加这道闸，快推（0.25 s/帧）和预热阶段的过渡帧会一起进 CSV——实测 181 帧录出 1285 行。
    static double fdFrom = -1.0, fdTo = -1.0;
    static double fdDtMin = 0.4 / 60.0, fdDtMax = 2.5 / 60.0;
    static bool fdGateReady = false;
    static System.IO.StreamWriter fdFrames = null, fdTiles = null, fdDecos = null, fdFilters = null;
    static System.Collections.Generic.List<SpriteRenderer> fdTileSrs = null;
    static System.Collections.Generic.List<Transform> fdTileTrs = null;

    struct TileSnap { public int idx; public float x, y, rz, sx, sy, r, g, b, a; public int so, en; }
    struct DecoSnap { public int idx; public byte kind; public float x, y, rz, sx, sy, r, g, b, a; public int so, en; }
    struct DecoCacheEntry { public int idx; public byte kind; public string prefix; public Transform tr; public SpriteRenderer sr; }
    struct FilterCacheEntry { public MonoBehaviour mb; public string name; public FieldInfo[] fields; }
    class DumpPacket
    {
        public int row; public double t;
        public float cpx, cpy, rotz, ortho, zs, stt, um;
        public int curFl; public string state;
        public float ppx, ppy, plx, ply, ts;
        public int capFps;
        public float flashTimer, flashDur, fov;
        public TileSnap[] tiles; public int tileCount;
        public DecoSnap[] decos; public int decoCount;
        public string filterBlock;
    }

    static DecoCacheEntry[] fdDecoCache = null;
    static List<FilterCacheEntry> fdFilterCache = null;
    static ConcurrentQueue<DumpPacket> dumpQueue = null;
    static ConcurrentQueue<DumpPacket> dumpPool = null;
    static AutoResetEvent dumpWake = null;
    static Thread dumpThread = null;
    static volatile bool dumpStop = false;
    static readonly object dumpLock = new object();

    // 连续录制模式：recstart>0 时按 recfps 均匀抓帧直到 recend
    static double recStart = -1.0;
    static double recEnd = -1.0;
    static double recFps = 30.0;
    static double nextRec = 0.0;
    static int recIdx = 0;
    // 全量砖时刻导出（与原版 floors[].entryTime 对表用）
    static bool dumpTimes = false;
    // 行星逐帧真值（planets=1）：每帧落盘当前砖 numPlanets、chosen 下标、每颗球的
    // 世界坐标 x/y 与私有字段 swirlTween（reflection 读，scrPlanet.cs:93）。
    static bool dumpPlanets = false;
    static double plFps = 120.0;
    static double plNext = -1e9;
    static StreamWriter plW = null;
    static System.Reflection.FieldInfo fiSwirlTween = null;
    static System.Reflection.FieldInfo fiDummy = null;
    static System.Reflection.FieldInfo fiPlanetIndex = null;
    static System.Reflection.FieldInfo fiCosmeticAngle = null;
    static System.Reflection.FieldInfo fiMovingToNext = null;
    static bool dumpPortal = false;
    static float dumpPortalTime = -1f;   // >0：跑到这个 songposition 时现场抓一次门的状态
    static bool portalLiveDumped = false;

    static int shotIdx = 0;
    static bool hudApplied = false;
    static float bootTime = 0f;
    static int phase = 0;
    static float phaseTime = 0f;
    static bool origHideEditorUI = false;
    static bool origHideGameplayUI = false;
    static bool prefsSaved = false;
    static bool didPlay = false;
    static int ablateLogCount = 0;

    // 现场抓传送门：跑到 dumpportaltime 那一帧，把末砖 alpha、cap/glow 的**当前** color、
    // 材质 _Alpha 打出来。目的：判原版门盘为什么是 173~178 灰（prefab 已经证明是白贴图+0.96）。
    void DumpPortalLive()
    {
        scrConductor c = scrConductor.instance;
        if (c == null) return;
        double t = c.songposition_minusi;
        if (t < dumpPortalTime) return;
        if (t > dumpPortalTime + 3.0) { portalLiveDumped = true; return; }

        StringBuilder sb = new StringBuilder();
        sb.Append("# song_t=").Append(F(t)).Append('\n');
        if (ADOBase.lm == null) { sb.Append("# no lm\n"); File.WriteAllText(Path.Combine(outdir, "portal_live.txt"), sb.ToString(), new UTF8Encoding(false)); portalLiveDumped = true; return; }
        var floors = ADOBase.lm.listFloors;
        scrFloor last = floors[floors.Count - 1];
        sb.Append("floors=").Append(floors.Count).Append(" isportal=").Append(last.isportal).Append('\n');

        Color fc = last.floorRenderer != null ? last.floorRenderer.color : Color.white;
        sb.Append("floor.color=(").Append(F(fc.r)).Append(',').Append(F(fc.g)).Append(',').Append(F(fc.b)).Append(',').Append(F(fc.a)).Append(")\n");
        try
        {
            FloorRenderer fr = last.floorRenderer;
            if (fr != null)
            {
                Material m = fr.material;
                sb.Append("floorRenderer.material=").Append(m == null ? "<null>" : m.name)
                  .Append(" hasAlphaProp=").Append(m != null && m.HasProperty(scrFloor.ShaderProperty_Alpha));
                if (m != null && m.HasProperty(scrFloor.ShaderProperty_Alpha))
                    sb.Append(" _Alpha=").Append(F(m.GetFloat(scrFloor.ShaderProperty_Alpha)));
                sb.Append('\n');
                sb.Append("floorRenderer.color=(").Append(F(fr.color.r)).Append(',').Append(F(fr.color.g)).Append(',').Append(F(fr.color.b)).Append(',').Append(F(fr.color.a)).Append(")\n");
            }
        }
        catch (Exception e) { sb.Append("floorRenderer dump err: ").Append(e.GetType().Name).Append('\n'); }

        SpriteRenderer[] srs = last.GetComponentsInChildren<SpriteRenderer>(true);
        sb.Append("SpriteRenderers=").Append(srs.Length).Append('\n');
        for (int i = 0; i < srs.Length; i++)
        {
            SpriteRenderer sr = srs[i];
            Color sc = sr.color;
            sb.Append("SR[").Append(i).Append("] go=").Append(sr.gameObject.name)
              .Append(" sprite=").Append(sr.sprite == null ? "<null>" : sr.sprite.name)
              .Append(" color=(").Append(F(sc.r)).Append(',').Append(F(sc.g)).Append(',').Append(F(sc.b)).Append(',').Append(F(sc.a)).Append(")")
              .Append(" order=").Append(sr.sortingOrder)
              .Append(" enabled=").Append(sr.enabled)
              .Append(" localScale=").Append(F(sr.transform.localScale.x)).Append(',').Append(F(sr.transform.localScale.y))
              .Append('\n');
        }
        string pp = Path.Combine(outdir, "portal_live.txt");
        File.WriteAllText(pp, sb.ToString(), new UTF8Encoding(false));
        portalLiveDumped = true;
        Log("dumped portal LIVE -> " + pp + "  at t=" + F(t));
    }

    static void Log(string s)
    {
        try { File.AppendAllText(LOGPATH, DateTime.Now.ToString("HH:mm:ss.fff") + "  " + s + Environment.NewLine, new UTF8Encoding(false)); }
        catch { }
    }

    static string F(double v) { return v.ToString("F3", CultureInfo.InvariantCulture); }
    // 6.49：只给 _UV2Offset 用。那张表必须给满 float 精度 —— %.3f 的量化在 _TileScale=10 + 2048² 贴图上
    // 就是 ±1.02 texel（docs/TRUTH.md §18.4），而它是 UnityEngine.Random.value 造的，源码推不回来。
    static string F6(double v) { return v.ToString("F6", CultureInfo.InvariantCulture); }
    static string C(Color c) { return c.r.ToString("F3", CultureInfo.InvariantCulture) + "," + c.g.ToString("F3", CultureInfo.InvariantCulture) + "," + c.b.ToString("F3", CultureInfo.InvariantCulture) + "," + c.a.ToString("F3", CultureInfo.InvariantCulture); }

    // 把材质颜色打出来之前，先把 sprite 纹理中心的**真实像素**读回来：
    // 用 Blit 到临时 RT 再 ReadPixels，绕过贴图未勾 readable 的限制。
    static string ReadTexCenter(Sprite sp)
    {
        if (sp == null) return "-";
        try
        {
            Texture2D t = sp.texture;
            if (t == null) return "<no-tex>";
            Rect r = sp.textureRect;
            RenderTexture rt = RenderTexture.GetTemporary(t.width, t.height, 0, RenderTextureFormat.ARGB32, RenderTextureReadWrite.sRGB);
            Graphics.Blit(t, rt);
            RenderTexture prev = RenderTexture.active;
            RenderTexture.active = rt;
            Texture2D t2 = new Texture2D(t.width, t.height, TextureFormat.RGBA32, false, false);
            t2.ReadPixels(new Rect(0f, 0f, (float)t.width, (float)t.height), 0, 0);
            t2.Apply();
            RenderTexture.active = prev;
            RenderTexture.ReleaseTemporary(rt);
            Color c = t2.GetPixel(Mathf.RoundToInt(r.x + r.width * 0.5f), Mathf.RoundToInt(r.y + r.height * 0.5f));
            UnityEngine.Object.Destroy(t2);
            return "(" + c.r.ToString("F3", CultureInfo.InvariantCulture) + "," + c.g.ToString("F3", CultureInfo.InvariantCulture) + "," + c.b.ToString("F3", CultureInfo.InvariantCulture) + "," + c.a.ToString("F3", CultureInfo.InvariantCulture) + ")";
        }
        catch (Exception e) { return "err:" + e.GetType().Name; }
    }

    // 把材质的 _Color / _RendererColor 打出来（用来判 portal cap 到底被哪层颜色调暗）
    static string MaterialColorStr(Material m)
    {
        if (m == null) return "-";
        try
        {
            string s = "";
            string[] props = new string[] { "_Color", "_RendererColor", "_TintColor" };
            for (int i = 0; i < props.Length; i++)
            {
                if (m.HasProperty(props[i]))
                {
                    Color c = m.GetColor(props[i]);
                    s += props[i] + "=(" + c.r.ToString("F3", CultureInfo.InvariantCulture) + "," + c.g.ToString("F3", CultureInfo.InvariantCulture) + "," + c.b.ToString("F3", CultureInfo.InvariantCulture) + "," + c.a.ToString("F3", CultureInfo.InvariantCulture) + ")";
                }
            }
            return s.Length == 0 ? "<no-color-prop>" : s;
        }
        catch { return "err"; }
    }

    // 混合模式真值：SrcBlend/DstBlend 枚举值（判是否 Sprites/Default 的 SrcAlpha/OneMinusSrcAlpha）
    static string BlendStr(Material m)
    {
        if (m == null) return "-";
        try
        {
            string s = "";
            if (m.HasProperty("_SrcBlend")) s += "Src=" + m.GetInt("_SrcBlend").ToString();
            if (m.HasProperty("_DstBlend")) s += (s.Length > 0 ? " " : "") + "Dst=" + m.GetInt("_DstBlend").ToString();
            return s.Length == 0 ? "<no-blend-prop>" : s;
        }
        catch { return "err"; }
    }

    // 把 scrVfxPlus 里每个滤镜组件的公开数值字段反射出来（用于滤镜真实参数取证）
    internal static void DumpFx(string path, double t)
    {
        StringBuilder sb = new StringBuilder();
        sb.Append("# song_t=").Append(F(t)).Append('\n');
        foreach (Camera cam0 in Camera.allCameras)
        {
            if (cam0 == null) continue;
            MonoBehaviour[] comps = cam0.GetComponents<MonoBehaviour>();
            foreach (MonoBehaviour mb in comps)
            {
                if (mb == null) continue;
                System.Type ty = mb.GetType();
                string n = ty.Name;
                bool hit = n.IndexOf("CameraFilterPack", System.StringComparison.OrdinalIgnoreCase) >= 0
                    || n.IndexOf("Blur", System.StringComparison.OrdinalIgnoreCase) >= 0
                    || n.IndexOf("Wide", System.StringComparison.OrdinalIgnoreCase) >= 0
                    || n.IndexOf("Arcade", System.StringComparison.OrdinalIgnoreCase) >= 0
                    || n.IndexOf("Chromatical", System.StringComparison.OrdinalIgnoreCase) >= 0
                    || n.IndexOf("FishEye", System.StringComparison.OrdinalIgnoreCase) >= 0
                    || n.IndexOf("Fisheye", System.StringComparison.OrdinalIgnoreCase) >= 0;
                if (!hit) continue;
                sb.Append("[CMP] ").Append(n).Append(" cam=").Append(cam0.name).Append(" enabled=").Append(mb.enabled);
                foreach (FieldInfo fi in ty.GetFields(BindingFlags.Public | BindingFlags.Instance))
                {
                    object val = null;
                    try { val = fi.GetValue(mb); } catch { continue; }
                    if (val is float) sb.Append(' ').Append(fi.Name).Append('=').Append(F((float)val));
                    else if (val is bool) sb.Append(' ').Append(fi.Name).Append('=').Append((bool)val ? "1" : "0");
                    else if (val is Color)
                    {
                        Color c = (Color)val;
                        sb.Append(' ').Append(fi.Name).Append("RGBA=")
                          .Append(c.r.ToString("F5", CultureInfo.InvariantCulture)).Append(',')
                          .Append(c.g.ToString("F5", CultureInfo.InvariantCulture)).Append(',')
                          .Append(c.b.ToString("F5", CultureInfo.InvariantCulture)).Append(',')
                          .Append(c.a.ToString("F5", CultureInfo.InvariantCulture));
                    }
                }
                FieldInfo txf = ty.GetField("TimeX", BindingFlags.NonPublic | BindingFlags.Instance);
                if (txf != null)
                {
                    try { object tv = txf.GetValue(mb); if (tv is float) sb.Append(" [privTimeX]=").Append(F((float)tv)); } catch { }
                }
                sb.Append('\n');
                if (mb.enabled)
                {
                    try
                    {
                        PropertyInfo mp = ty.GetProperty("material", BindingFlags.NonPublic | BindingFlags.Instance);
                        Material mat = (mp != null) ? (mp.GetValue(mb, null) as Material) : null;
                        if (mat != null)
                        {
                            sb.Append("[MAT] ").Append(n).Append(" shader=").Append(mat.shader != null ? mat.shader.name : "null");
                            string[] fprops = { "_TimeX", "_Value", "_Value1", "_Value2", "_Value3", "_Value4", "_Value5", "_Value6", "_Value7", "_SizeX", "_SizeY", "_Speed", "_Distortion", "_Fade" };
                            foreach (string fp in fprops)
                            {
                                if (mat.HasProperty(fp)) sb.Append(' ').Append(fp).Append('=').Append(mat.GetFloat(fp).ToString("F6", CultureInfo.InvariantCulture));
                            }
                            string[] cprops = { "_PColor", "_PColor2" };
                            foreach (string cp in cprops)
                            {
                                if (mat.HasProperty(cp)) { Color cc = mat.GetColor(cp); sb.Append(' ').Append(cp).Append("RGBA=").Append(cc.r.ToString("F5", CultureInfo.InvariantCulture)).Append(',').Append(cc.g.ToString("F5", CultureInfo.InvariantCulture)).Append(',').Append(cc.b.ToString("F5", CultureInfo.InvariantCulture)).Append(',').Append(cc.a.ToString("F5", CultureInfo.InvariantCulture)); }
                            }
                            if (mat.HasProperty("_MainTex"))
                            {
                                Vector2 ts = mat.GetTextureScale("_MainTex");
                                Vector2 to = mat.GetTextureOffset("_MainTex");
                                sb.Append(" _MainTex_ST=").Append(ts.x.ToString("F6", CultureInfo.InvariantCulture)).Append(',').Append(ts.y.ToString("F6", CultureInfo.InvariantCulture)).Append(',').Append(to.x.ToString("F6", CultureInfo.InvariantCulture)).Append(',').Append(to.y.ToString("F6", CultureInfo.InvariantCulture));
                            }
                            sb.Append('\n');
                        }
                    }
                    catch { }
                }
            }
        }
        // 6.173：VideoBloom 不在 Camera 组件里，也要在**目标帧**留下实参（旧的 nobloom 日志只打首帧，
        //   会被开头 4277 的 777 误导）。这里逐帧写，用来定 bloom 的 intensity/threshold/tint 到底是多少。
        UnityEngine.Object[] vbs = Resources.FindObjectsOfTypeAll(typeof(VideoBloom));
        for (int i = 0; i < vbs.Length; i++)
        {
            VideoBloom vb = vbs[i] as VideoBloom;
            if (vb == null) continue;
            sb.Append("[VB] ").Append(i).Append(" en=").Append(vb.enabled)
              .Append(" Th=").Append(F(vb.Threshold))
              .Append(" Master=").Append(F(vb.MasterAmount))
              .Append(" Medium=").Append(F(vb.MediumAmount))
              .Append(" Large=").Append(F(vb.LargeAmount))
              .Append(" Kernel=").Append(F(vb.KernelSize))
              .Append(" MKS=").Append(F(vb.MediumKernelScale))
              .Append(" LKS=").Append(F(vb.LargeKernelScale))
              .Append(" thr=").Append(F(vb.Threshold))
              .Append(" tint=").Append(vb.Tint.r.ToString("F3", CultureInfo.InvariantCulture)).Append('/').Append(vb.Tint.g.ToString("F3", CultureInfo.InvariantCulture)).Append('/').Append(vb.Tint.b.ToString("F3", CultureInfo.InvariantCulture))
              .Append(" blend=").Append(vb.BlendMode.ToString()).Append('\n');
        }
        File.WriteAllText(path, sb.ToString());
    }

    static byte Enc8(byte v)
    {
        double c = v / 255.0;
        double o = (c <= 0.0031308) ? (c * 12.92) : (1.055 * Math.Pow(c, 1.0 / 2.4) - 0.055);
        int iv = (int)Math.Round(o * 255.0);
        if (iv < 0) iv = 0;
        if (iv > 255) iv = 255;
        return (byte)iv;
    }

    void Awake()
    {
        bootTime = Time.realtimeSinceStartup;
        LoadCfg();
        try { Directory.CreateDirectory(outdir); } catch { }
        Log("Probe v3 awake  outdir=" + outdir + " shots=[" + JoinShots() + "] ablate=[" + string.Join(",", ablate.ToArray()) + "]");
        Log("  flags probeX=" + F(probeX) + " noSprite=" + noSprite + " killSprite=" + killSprite + " noPart=" + noPart + " killGlow=" + killGlow + " ablateAny=" + ablateAny + " ablateSo=" + ablateSo.Count + " ablateLayer=" + ablateLayer.Count + " hideTex=" + hideTex.Count + " killBig=" + F(killBig) + " refWhite=" + F(refWhite) + " paint=" + paintMode + " abFrom=" + F(abFrom) + " abTo=" + F(abTo));
        Log("  chart=" + chart + "  start=" + F(startTime) + "  nohud=" + nohud + " auto=" + autoRun + " exit=" + exitAtEnd);
        if (rFps > 0)
        {
            renderMode = true;
            GameObject drv = new GameObject("OrbitFrameDriver");
            UnityEngine.Object.DontDestroyOnLoad(drv);
            FrameDriver fd = drv.AddComponent<FrameDriver>();
            fd.fps = rFps; fd.from = rFrom; fd.to = rTo; fd.dir = outdir; fd.coarse = rCoarse;
            fd.doExit = exitAtEnd;
            fd.serve = rServe;
            fd.reqFile = string.IsNullOrEmpty(rReqFile) ? Path.Combine(outdir, "req.txt") : rReqFile;
            fd.listFile = rListFile;
            fd.pre = rPre;
            fd.tcp = rTcp;
            if (!string.IsNullOrEmpty(rTcp)) ProbeServer.Start(rTcp);
            Log("frame-driver armed  fps=" + rFps + " from=" + F(rFrom) + " to=" + F(rTo) + " dir=" + outdir + " exit=" + exitAtEnd
                + " serve=" + rServe + " pre=" + F(rPre) + " tcp=" + rTcp);
        }
    }

    static string JoinShots()
    {
        StringBuilder sb = new StringBuilder();
        for (int i = 0; i < shots.Count; i++) { if (i > 0) sb.Append(","); sb.Append(F(shots[i])); }
        return sb.ToString();
    }

    static void LoadCfg()
    {
        if (!File.Exists(CFGPATH)) { Log("no cfg, defaults"); return; }
        string[] lines = File.ReadAllLines(CFGPATH);
        for (int i = 0; i < lines.Length; i++)
        {
            string ln = lines[i].Trim();
            if (ln.Length == 0 || ln.StartsWith("#")) continue;
            int eq = ln.IndexOf('=');
            if (eq <= 0) continue;
            string k = ln.Substring(0, eq).Trim().ToLowerInvariant();
            string v = ln.Substring(eq + 1).Trim();
            if (k == "outdir") outdir = v;
            else if (k == "chart") chart = v;
            else if (k == "precap") preCap = (v == "1");
            else if (k == "manual") manualPlay = (v == "1");
            else if (k == "failquit") failQuit = (v == "1");
            else if (k == "planets") dumpPlanets = (v == "1");
            else if (k == "plfps") double.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out plFps);
            else if (k == "start")
            {
                double d; if (double.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out d)) startTime = d;
            }
            else if (k == "shots")
            {
                shots.Clear();
                string[] parts = v.Split(new char[] { ',', ';', ' ' }, StringSplitOptions.RemoveEmptyEntries);
                for (int j = 0; j < parts.Length; j++)
                {
                    double d;
                    if (double.TryParse(parts[j], NumberStyles.Float, CultureInfo.InvariantCulture, out d)) shots.Add(d);
                }
                shots.Sort();
            }
            else if (k == "ablate")
            {
                ablate.Clear();
                string[] parts = v.Split(new char[] { ',', ';', ' ' }, StringSplitOptions.RemoveEmptyEntries);
                for (int j = 0; j < parts.Length; j++) ablate.Add(parts[j]);
            }
            else if (k == "hidetex")
            {
                hideTex.Clear();
                string[] parts = v.Split(new char[] { ',', ';', ' ' }, StringSplitOptions.RemoveEmptyEntries);
                for (int j = 0; j < parts.Length; j++) hideTex.Add(parts[j]);
            }
            else if (k == "rfps") int.TryParse(v, NumberStyles.Integer, CultureInfo.InvariantCulture, out rFps);
            else if (k == "rfrom") double.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out rFrom);
            else if (k == "rto") double.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out rTo);
            else if (k == "rcoarse") double.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out rCoarse);
            else if (k == "rserve") rServe = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "rreq") rReqFile = v;
            else if (k == "rlist") rListFile = v;
            else if (k == "rpre") double.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out rPre);
            else if (k == "rtcp") rTcp = v;
            else if (k == "framedump") frameDump = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "fdstride") int.TryParse(v, NumberStyles.Integer, CultureInfo.InvariantCulture, out fdStride);
            else if (k == "fdtiles") int.TryParse(v, NumberStyles.Integer, CultureInfo.InvariantCulture, out fdTileHalf);
            else if (k == "fddeco") int.TryParse(v, NumberStyles.Integer, CultureInfo.InvariantCulture, out fdDecoStride);
            else if (k == "nodisk") NoDisk = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "fastpipe") FastPipe = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "sceneinv") sceneInv = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "paint") paintMode = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "killglow") killGlow = (v == "1" || v.ToLowerInvariant() == "true");
                else if (k == "killsprite") killSprite = (v == "1" || v.ToLowerInvariant() == "true");
                else if (k == "nosprite") noSprite = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "nopart") noPart = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "killdeco") killDeco = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "ablateexact") ablateExact = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "nohud") nohud = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "uidump") uiDump = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "auto") autoRun = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "dumpdeco") dumpdeco = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "dumpbg") dumpbg = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "killbg") killBg = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "killflash") killFlash = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "killquad") killQuad = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "killbig") { float kb2; if (float.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out kb2)) killBig = kb2; }
            else if (k == "killobj") { foreach (string s0 in v.Split(',')) if (s0.Trim().Length > 0) killObj.Add(s0.Trim()); }
            else if (k == "offcomp") { foreach (string s0 in v.Split(',')) if (s0.Trim().Length > 0) offComp.Add(s0.Trim()); }
            else if (k == "dumpbig") { float db2; if (float.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out db2)) { killBig = db2; killBigDumpOnly = true; } }
            else if (k == "dumpfloor") dumpFloor = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "dumpfx") dumpFx = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "meshdump") dumpMesh = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "uvdump") dumpUv = (v == "1" || v.ToLowerInvariant() == "true");
        else if (k == "uvoffdump") dumpUvOff = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "matdump") dumpMat = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "dumpall") dumpall = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "refwhite") { float rw; if (float.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out rw)) refWhite = rw; }
            else if (k == "dumpcamrt") dumpCamRT = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "probet") { double pv2; if (double.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out pv2)) probeT = pv2; }
            else if (k == "ablateany") ablateAny = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "ablatelayer")
            {
                ablateLayer.Clear();
                string[] parts0 = v.Split(',');
                for (int pi = 0; pi < parts0.Length; pi++)
                {
                    string t0 = parts0[pi].Trim();
                    if (t0.Length > 0) ablateLayer.Add(t0);
                }
            }
            else if (k == "abfrom")
            {
                double dv;
                if (double.TryParse(v, System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out dv)) abFrom = dv;
            }
            else if (k == "abto")
            {
                double dv;
                if (double.TryParse(v, System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out dv)) abTo = dv;
            }
            else if (k == "paintcov")
            {
                // paintcov：按「屏幕覆盖百分比」批量涂色/关闭，用来二分出「谁在铺满整屏」
                float pv;
                if (float.TryParse(v, System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out pv)) paintCov = pv;
            }
            else if (k == "probe")
            {
                // probe=x,y：列出「屏幕矩形覆盖该点」的所有 SpriteRenderer（含颜色/alpha/排序），
                // 用来回答「这个像素到底由谁画」——比按名字猜快得多
                string[] pp = v.Split(new char[] { ',', ';' }, StringSplitOptions.RemoveEmptyEntries);
                float px, py;
                if (pp.Length == 2 &&
                    float.TryParse(pp[0].Trim(), System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out px) &&
                    float.TryParse(pp[1].Trim(), System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out py))
                { probeX = px; probeY = py; }
            }
            else if (k == "probeidx")
            {
                string[] pr = v.Split(new char[] { ':', ',' }, StringSplitOptions.RemoveEmptyEntries);
                int i0, i1;
                if (pr.Length == 1 && int.TryParse(pr[0].Trim(), out i0)) { probeIdxMin = i0; probeIdxMax = i0; }
                else if (pr.Length == 2 && int.TryParse(pr[0].Trim(), out i0) && int.TryParse(pr[1].Trim(), out i1)) { probeIdxMin = i0; probeIdxMax = i1; }
            }
            else if (k == "orderdump") orderDump = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "texdump") texDump = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "nofilter") noFilter = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "delfilter") { delFilter = v; noFilter = true; }
            else if (k == "killall") killAll = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "killmesh") killMesh = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "meshlist") meshList = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "killmeshfilter")
            {
                meshFilter.Clear();
                string[] pf = v.Split(',');
                for (int pi = 0; pi < pf.Length; pi++)
                {
                    string t1 = pf[pi].Trim();
                    if (t1.Length > 0) meshFilter.Add(t1);
                }
            }
            else if (k == "noplanet") noPlanet = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "ablateso")
            {
                ablateSo.Clear();
                string[] ps2 = v.Split(new char[] { ',', ';', ' ' }, StringSplitOptions.RemoveEmptyEntries);
                for (int j = 0; j < ps2.Length; j++)
                {
                    int iv;
                    if (int.TryParse(ps2[j], NumberStyles.Integer, CultureInfo.InvariantCulture, out iv)) ablateSo.Add(iv);
                }
            }
            else if (k == "setfield")
            {
                // 6.363：setfield=TypeFragment:FieldName:Value —— 直接改组件 C# 字段。
                //   必须用字段而不是材质 SetFloat：IL 显示 OnRenderImage 每帧都 SetFloat 一遍全部属性，
                //   Update 里写的材质值会被覆盖；而字段只在 SetFilter/构造时写，所以改字段才是稳定的注入点。
                string[] sf = v.Split(':');
                if (sf.Length >= 3)
                {
                    float sv;
                    if (float.TryParse(sf[2], NumberStyles.Float, CultureInfo.InvariantCulture, out sv))
                    {
                        Probe.SetFields.Add(new string[] { sf[0].Trim(), sf[1].Trim(), sv.ToString("R", CultureInfo.InvariantCulture) });
                        Log("SETFIELD parsed " + sf[0].Trim() + " " + sf[1].Trim() + "=" + sf[2].Trim() + " n=" + Probe.SetFields.Count);
                    }
                }
            }
            else if (k == "setprop")
            {
                // 6.363：黑盒槽位定位 —— setprop=ShaderNameFragment:PropName:Value
                //   对 shader 名含 Fragment 的所有已加载材质每帧重申 SetFloat，用来定位 CB 槽语义。
                //   注意：只能用「改谁 ⇒ 哪个约束动」来判读，绝不拿它调参。
                string[] sp = v.Split(':');
                if (sp.Length >= 3)
                {
                    float sv;
                    if (float.TryParse(sp[2], NumberStyles.Float, CultureInfo.InvariantCulture, out sv))
                    {
                        Probe.SetProps.Add(new string[] { sp[0].Trim(), sp[1].Trim(), sv.ToString("R", CultureInfo.InvariantCulture) });
                        Log("SETPROP parsed " + sp[0].Trim() + " " + sp[1].Trim() + "=" + sp[2].Trim() + " n=" + Probe.SetProps.Count);
                    }
                }
            }
            else if (k == "settex")
            {
                // 7.0：settex=ShaderFragment:PropName:mode(grid|grid8|uramp|vramp)
                string[] st = v.Split(':');
                if (st.Length >= 3)
                {
                    Probe.SetTexes.Add(new string[] { st[0].Trim(), st[1].Trim(), st[2].Trim() });
                    Log("SETTEX parsed " + st[0].Trim() + " " + st[1].Trim() + "=" + st[2].Trim());
                }
            }
            else if (k == "nobloom") nobloom = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "noflash") { noFlashSel = v; noFlash = (v != "0"); }
            else if (k == "dumpflasht") { float q; if (float.TryParse(v, System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out q)) dumpFlashT = q; dumpFlash = true; }
                else if (k == "dumpflash") dumpFlash = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "nohom") noHom = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "rottrace") {
                string[] rr = v.Split(':');
                rotTrace = (rr[0] == "1" || rr[0].ToLowerInvariant() == "true");
                if (rr.Length >= 3) {
                    double a, b;
                    if (double.TryParse(rr[1], NumberStyles.Float, CultureInfo.InvariantCulture, out a) &&
                        double.TryParse(rr[2], NumberStyles.Float, CultureInfo.InvariantCulture, out b)) { rotTMin = a; rotTMax = b; }
                }
            }
            else if (k == "tiledump") tileDump = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "exit") exitAtEnd = (v == "1" || v.ToLowerInvariant() == "true");
            else if (k == "encode") srgbEncode = !(v.ToLowerInvariant() == "none" || v == "0");
            else if (k == "format") rawFormat = (v.ToLowerInvariant() == "raw");
            else if (k == "recstart")
            {
                double d; if (double.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out d)) recStart = d;
            }
            else if (k == "dumptimes") dumpTimes = (v == "1" || v.ToLowerInvariant() == "true");
                else if (k == "dumpportal") dumpPortal = (v == "1" || v.ToLowerInvariant() == "true");
        else if (k == "dumpportaltime") { float.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out dumpPortalTime); }
            else if (k == "recend")
            {
                double d; if (double.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out d)) recEnd = d;
            }
            else if (k == "recfps")
            {
                double d; if (double.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out d) && d > 0.5) recFps = d;
            }
        }
    }

    void ApplyHud()
    {
        try
        {
            origHideEditorUI = Persistence.hideEditorUIDuringAutoplay;
            origHideGameplayUI = Persistence.hideGameplayUIDuringAutoplay;
            prefsSaved = true;
            Persistence.hideEditorUIDuringAutoplay = true;
            Persistence.hideGameplayUIDuringAutoplay = true;
            RDC.noHud = true;
            Log("HUD off: RDC.noHud=true, hideEditorUIDuringAutoplay=true, hideGameplayUIDuringAutoplay=true");
        }
        catch (Exception e) { Log("HUD off FAILED: " + e.Message); }
        try
        {
            int hidden = 0;
            UnityEngine.Object[] all = Resources.FindObjectsOfTypeAll(typeof(GameObject));
            for (int i = 0; i < all.Length; i++)
            {
                GameObject go = all[i] as GameObject;
                if (go == null) continue;
                string nm = go.name;
                if (nm.IndexOf("Mod Manager", StringComparison.OrdinalIgnoreCase) >= 0 ||
                    nm.IndexOf("UnityModManager", StringComparison.OrdinalIgnoreCase) >= 0)
                {
                    if (go.activeSelf) { go.SetActive(false); hidden++; }
                }
            }
            if (hidden > 0) Log("hid UMM windows: " + hidden);
        }
        catch (Exception e) { Log("hide UMM FAILED: " + e.Message); }
        hudApplied = true;
    }

    static int bloomOffCount = 0;

    // noflash=1：关掉谱面的 Flash 平面（cam.flashPlusRendererFg / Bg）。
    //   用来判定「黑底 Flash 是在 VideoBloom 之前还是之后合成的」：原版 bloom 的源若不含它，
    //   那么关掉 Flash 后 ΔG(bloom) 不应变大（说明 Flash 在 bloom 之后）。
    static bool noFlash = false;
    // 6.189：noflash=fg / bg 只关单个平面（三个对象：Flash、FlashPlusBackground、FlashPlusForeground）
    static string noFlashSel = "";
    static int flashOffCount = 0;
    // 6.191：dumpflash=1 → 打印三个 Flash 平面的 material.color（找「第二层黑」的来源）
    static bool dumpFlash = false;
    static float dumpFlashT = -1f;
    static int flashDumpCount = 0;
    // 6.271: 原版真值时间锚 —— songposition_minusi 是 ADOFAI 官方 chart 时间，currentFloorID 是当前砖序号
    public static string TimeTag()
    {
        string s = "";
        try { if (ADOBase.conductor != null) s += " song=" + ADOBase.conductor.songposition_minusi.ToString("F4", CultureInfo.InvariantCulture); } catch (Exception) { }
        try { if (scrController.instance != null) s += " floor=" + scrController.instance.currentFloorID + " seq=" + scrController.instance.currentSeqID; } catch (Exception) { }
        try
        {
            scrPlanet p1 = (scrController.instance != null) ? scrController.instance.chosenPlanet : null;
            if (p1 != null && p1.currfloor != null) s += " cseq=" + p1.currfloor.seqID;
        }
        catch (Exception) { }
        return s;
    }
    void DumpFlash()
    {
        if (!dumpFlash) return;
        if (dumpFlashT >= 0f && Math.Abs(FrameDriver.vNow - dumpFlashT) > 1.0 / 60.0 + 1e-6) return;
        if (dumpFlashT < 0f && abFrom >= 0.0 && !(FrameDriver.vNow >= abFrom && FrameDriver.vNow <= abTo)) return;
        if (dumpFlashT < 0f && flashDumpCount >= 200) return;
        if (flashDumpCount == 0)
        {
            // ffxFlashPlus.StartEffect 的开关条件：effects!=Minimum && (quality!=Low || FG)
            try
            {
                Log(string.Format(CultureInfo.InvariantCulture, "dumpflash QUALITY effects={0} quality={1}",
                    ADOBase.controller.visualEffects, ADOBase.controller.visualQuality));
            }
            catch (Exception e) { Log("dumpflash QUALITY fail " + e.Message); }
        }
        UnityEngine.Object[] mr = Resources.FindObjectsOfTypeAll(typeof(MeshRenderer));
        for (int i = 0; i < mr.Length; i++)
        {
            MeshRenderer r = mr[i] as MeshRenderer;
            if (r == null) continue;
            string go = r.gameObject.name.ToLowerInvariant();
            if (!(go.Contains("flashplus") || go == "flash" || go.Contains("strobe"))) continue;
            Material m = r.material;
            Color c = (m != null) ? m.color : Color.clear;
            float a2 = (m != null && m.HasProperty("_Alpha")) ? m.GetFloat("_Alpha") : -1f;
            Vector3 ls = r.transform.lossyScale;
            // 6.209：角色归一 + 层序真值（判定 plane 到底是谁、以及 BG 黑闪为何是 0）
            string role = "?";
            try
            {
                scrCamera sc = scrCamera.instance;
                if (sc != null)
                {
                    if (sc.flashPlusRendererFg == r) role = "ROLE_FG";
                    else if (sc.flashPlusRendererBg == r) role = "ROLE_BG";
                }
            }
            catch (Exception) { }
            if (r.gameObject.name.ToLowerInvariant() == "flash") role = "ROLE_LEGACY";
            string texn = (m != null && m.HasProperty("_MainTex") && m.GetTexture("_MainTex") != null) ? m.GetTexture("_MainTex").name : "-";
            string shn = (m != null && m.shader != null) ? m.shader.name : "-";
            string extra = string.Format(CultureInfo.InvariantCulture, " tex={0} shader={1}", texn, shn) +
                string.Format(CultureInfo.InvariantCulture,
                " role={0} so={1} layer={2} mat={3}", role, r.sortingOrder, r.gameObject.layer,
                m != null ? m.name : "-");
            Log(string.Format(CultureInfo.InvariantCulture,
                "dumpflash {0} en={1} col=({2:F3},{3:F3},{4:F3},{5:F3}) _Alpha={6:F3} ls=({7:F1},{8:F1},{9:F1}){10}",
                r.gameObject.name, r.enabled ? 1 : 0, c.r, c.g, c.b, c.a, a2, ls.x, ls.y, ls.z, extra) + TimeTag());
        }
        try
        {
            UnityEngine.Object[] fxs = Resources.FindObjectsOfTypeAll(typeof(ffxFlashPlus));
            int n = 0;
            for (int q = 0; q < fxs.Length; q++)
            {
                ffxFlashPlus f = fxs[q] as ffxFlashPlus;
                if (f == null) continue;
                n++;
                Log(string.Format(CultureInfo.InvariantCulture,
                    "flashinst fg={0} floorID={1} start={2:F4} dur={3:F4} sa={4:F3} ea={5:F3} trig={6}",
                    f.FG ? 1 : 0, f.floorID, f.startTime, f.duration, f.startColor.a, f.endColor.a, f.triggered ? 1 : 0));
            }
            Log("flashinst count=" + n);
            try
            {
                int pc = -1;
                if (ADOBase.controller != null && ADOBase.controller.visualEffects != null) { }
                scrVfxPlus vp = scrVfxPlus.instance;
                if (vp != null && vp.pausedTweens != null) pc = vp.pausedTweens.Count;
                Log(string.Format(CultureInfo.InvariantCulture,
                    "flashctx pausedTweens={0} timeScale={1:F3} deltaTime={2:F5} captureDelta={3:F5} unscaledDelta={4:F5}",
                    pc, Time.timeScale, Time.deltaTime, Time.captureDeltaTime, Time.unscaledDeltaTime));
            }
            catch (Exception e2) { Log("flashctx fail " + e2.Message); }
        }
        catch (Exception e) { Log("flashinst dump fail " + e.Message); }
        flashDumpCount++;
    }
    void ForceNoFlash()
    {
        int off = 0;
        // 只关「整屏 Flash 平面」，不要碰 TileFlash（那是砖上的亮闪，会污染 bloom 源对比）
        UnityEngine.Object[] mr = Resources.FindObjectsOfTypeAll(typeof(MeshRenderer));
        for (int i = 0; i < mr.Length; i++)
        {
            MeshRenderer r = mr[i] as MeshRenderer;
            if (r == null) continue;
            string go = r.gameObject.name.ToLowerInvariant();
            bool hit = go.Contains("flashplus") || go == "flash" || go.Contains("strobe");
            if (hit && noFlashSel == "fg" && !go.Contains("foreground")) hit = false;
            if (hit && noFlashSel == "bg" && !go.Contains("background")) hit = false;
            if (hit && r.enabled)
            {
                r.enabled = false;
                if (flashOffCount < 8) Log("noflash: off mr " + r.gameObject.name);
                flashOffCount++;
                off++;
            }
        }
    }


    // nohom=1：把 BgCamStatic 的 clearFlags 复位成 SolidColor（清屏），
    //   用来判定 86.5 的巨大彩虹光场是不是 HallOfMirrors 的屏幕累积。
    static bool noHom = false;
    static int homOffCount = 0;
    void ForceNoHom()
    {
        scrController sc = scrController.instance;
        if (sc == null) return;
        Camera c = null;
        Type t = typeof(scrController);
        string[] names = new string[] { "bgcamstatic", "Bgcamstatic", "bgCamStatic" };
        for (int i = 0; i < names.Length && c == null; i++)
        {
            FieldInfo f = t.GetField(names[i], BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Static);
            if (f != null) { c = f.GetValue(f.IsStatic ? null : (object)sc) as Camera; }
            if (c == null)
            {
                PropertyInfo p = t.GetProperty(names[i], BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Static);
                if (p != null) { try { c = p.GetValue(p.GetGetMethod(true).IsStatic ? null : (object)sc, null) as Camera; } catch { } }
            }
        }
        if (c == null)
        {
            GameObject g = GameObject.Find("BgCamStatic");
            if (g != null) c = g.GetComponent<Camera>();
        }
        if (c == null) { if (homOffCount < 2) { Log("nohom: bgcamstatic not found"); homOffCount++; } return; }
        if (c.clearFlags != CameraClearFlags.SolidColor)
        {
            c.clearFlags = CameraClearFlags.SolidColor;
            c.backgroundColor = Color.black;
            if (homOffCount < 4) Log("nohom: " + c.name + " clearFlags -> SolidColor");
            homOffCount++;
        }
    }

    void ForceNoBloom()
    {
        int off = 0;
        UnityEngine.Object[] vbs = Resources.FindObjectsOfTypeAll(typeof(VideoBloom));
        for (int i = 0; i < vbs.Length; i++)
        {
            VideoBloom vb = vbs[i] as VideoBloom;
            if (vb == null) continue;
            // 6.178：光 vb.enabled=false 不够 —— 谱面 4316 的 ffxBloomPlus 事件会在 LateUpdate 里
            //   把 enabled 再打开（实测 86.517 的 fx 记录仍是 en=True），所以还要把强度清零：
            //   OnRenderImage 里 MasterAmount==0 直接 Blit 原图，等于彻底关掉。
            if (vb.enabled || vb.MasterAmount != 0f)
            {
                if (bloomOffCount < 3) Log("nobloom: disabling VideoBloom[" + i + "] Master=" + F(vb.MasterAmount) + " Medium=" + F(vb.MediumAmount) + " Large=" + F(vb.LargeAmount) + " Th=" + F(vb.Threshold) + " Kernel=" + F(vb.KernelSize) + " blend=" + vb.BlendMode);
                vb.enabled = false;
                vb.MasterAmount = 0f;
                vb.MediumAmount = 0f;
                vb.LargeAmount = 0f;
                bloomOffCount++;
                off++;
            }
        }
    }

    static int filterOffCount = 0;

    // nofilter：关掉所有后处理滤镜（CameraFilterPack* / FallingPetals / PolarScreen），看"裸画面"到底有什么
    // delfilter=xxx：只关掉名字里含 xxx 的那一个（大小写不敏感），用于单滤镜归因
    // 6.246：把「当前启用」的滤镜组件自己的 material 上真实传进去的值全部打出来
    //   （GlowColor 到底是不是红、Intensity/Amount 真实值），用反射拿 private Material。
    void DumpCmpMats()
    {
        Camera[] cams = Camera.allCameras;
        for (int ci = 0; ci < cams.Length; ci++)
        {
            Camera c = cams[ci];
            if (c == null) continue;
            MonoBehaviour[] cs = c.GetComponents<MonoBehaviour>();
            for (int i = 0; i < cs.Length; i++)
            {
                MonoBehaviour mb = cs[i];
                if (mb == null || !mb.enabled) continue;
                string tn = mb.GetType().Name;
                if (tn.IndexOf("CameraFilterPack", StringComparison.OrdinalIgnoreCase) < 0 &&
                    tn.IndexOf("VideoBloom", StringComparison.OrdinalIgnoreCase) < 0) continue;
                Material mt = null;
                try
                {
                    System.Reflection.FieldInfo fi = mb.GetType().GetField("material",
                        System.Reflection.BindingFlags.Instance | System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.NonPublic);
                    if (fi != null) mt = fi.GetValue(mb) as Material;
                }
                catch { mt = null; }
                Log("[CMAT] " + tn + " mat=" + (mt == null ? "null" : mt.name + "|" + (mt.shader == null ? "?" : mt.shader.name)));
                if (mt == null) continue;
                int pc = 0;
                try { pc = mt.shader.GetPropertyCount(); } catch { pc = 0; }
                for (int j = 0; j < pc; j++)
                {
                    UnityEngine.Rendering.ShaderPropertyType pt;
                    try { pt = mt.shader.GetPropertyType(j); } catch { continue; }
                    string pn;
                    try { pn = mt.shader.GetPropertyName(j); } catch { continue; }
                    bool isScalar = pt == UnityEngine.Rendering.ShaderPropertyType.Float
                                 || pt == UnityEngine.Rendering.ShaderPropertyType.Range;
                    if (isScalar)
                    {
                        float fv; try { fv = mt.GetFloat(pn); } catch { continue; }
                        string tag = pt == UnityEngine.Rendering.ShaderPropertyType.Range ? "[R]" : "[F]";
                        Log("[CMAT]   " + pn + tag + "=" + fv.ToString("F4", CultureInfo.InvariantCulture));
                    }
                    else if (pt == UnityEngine.Rendering.ShaderPropertyType.Vector)
                    {
                        Vector4 vv; try { vv = mt.GetVector(pn); } catch { continue; }
                        Log("[CMAT]   " + pn + "=(" + vv.x.ToString("F3", CultureInfo.InvariantCulture) + "," + vv.y.ToString("F3", CultureInfo.InvariantCulture) + "," + vv.z.ToString("F3", CultureInfo.InvariantCulture) + "," + vv.w.ToString("F3", CultureInfo.InvariantCulture) + ")");
                    }
                    else if (pt == UnityEngine.Rendering.ShaderPropertyType.Color)
                    {
                        Color cc; try { cc = mt.GetColor(pn); } catch { continue; }
                        Log("[CMAT]   " + pn + "=[" + cc.r.ToString("F3", CultureInfo.InvariantCulture) + "," + cc.g.ToString("F3", CultureInfo.InvariantCulture) + "," + cc.b.ToString("F3", CultureInfo.InvariantCulture) + "," + cc.a.ToString("F3", CultureInfo.InvariantCulture) + "]");
                    }
                }
            }
        }
    }
    void DumpFilterOrder()
    {
        if (!orderDump || orderDumpN > 0) return;
        orderDumpN++;
        Camera[] cams = Camera.allCameras;
        for (int ci = 0; ci < cams.Length; ci++)
        {
            Camera c = cams[ci];
            if (c == null) continue;
            MonoBehaviour[] ocs = c.GetComponents<MonoBehaviour>();
            Log("[ORD] cam=" + c.name + " depth=" + c.depth.ToString() + " comps=" + ocs.Length.ToString());
            for (int i = 0; i < ocs.Length; i++)
            {
                MonoBehaviour m2 = ocs[i];
                if (m2 == null) continue;
                Log("[ORD]   " + i.ToString() + " " + m2.GetType().Name + " enabled=" + m2.enabled.ToString());
            }
        }
    }
    // killbg：关掉 BG 相机下的默认背景物件（lofi-bg 精灵 / Quad 网格），用来判定绿场来源
    // killbig / dumpbig：把所有 Renderer 的包围盒投到主相机屏幕空间，面积超过阈值的列出来（dumpbig 只列不杀，
    //   killbig 直接关掉），用来定位"屏幕空间大色块（如 1440x1028 绿场）到底是哪个物件画的"。
    void ApplyKillBig()
    {
        Camera mc = Camera.main;
        if (mc == null)
        {
            Camera[] cams0 = Camera.allCameras;
            if (cams0.Length > 0) mc = cams0[0];
        }
        if (mc == null) return;
        Renderer[] rs = Resources.FindObjectsOfTypeAll<Renderer>();
        int hit = 0;
        foreach (Renderer r in rs)
        {
            if (r == null || r.gameObject == null) continue;
            if (r.hideFlags != HideFlags.None) continue;
            if (!r.gameObject.scene.IsValid()) continue;
            Bounds b = r.bounds;
            Vector3 c0 = b.center;
            Vector3 e = b.extents;
            float x0 = float.MaxValue, x1 = float.MinValue, y0 = float.MaxValue, y1 = float.MinValue;
            for (int i = 0; i < 8; i++)
            {
                Vector3 p = c0 + new Vector3((i & 1) == 0 ? -e.x : e.x, (i & 2) == 0 ? -e.y : e.y, (i & 4) == 0 ? -e.z : e.z);
                Vector3 sp = mc.WorldToScreenPoint(p);
                if (sp.z <= 0f) { x0 = 0; x1 = 1920; y0 = 0; y1 = 1080; break; }
                if (sp.x < x0) x0 = sp.x;
                if (sp.x > x1) x1 = sp.x;
                if (sp.y < y0) y0 = sp.y;
                if (sp.y > y1) y1 = sp.y;
            }
            float area = (x1 - x0) * (y1 - y0);
            if (area < killBig) continue;
            SpriteRenderer sr0 = r as SpriteRenderer;
            string mat = "-";
            Color col = Color.white;
            if (sr0 != null)
            {
                col = sr0.color;
                if (sr0.sharedMaterial != null) mat = sr0.sharedMaterial.name;
            }
            else
            {
                if (r.sharedMaterial != null)
                {
                    mat = r.sharedMaterial.name;
                    if (r.sharedMaterial.HasProperty("_Color")) col = r.sharedMaterial.color;
                }
            }
            string key = r.gameObject.name + "|" + mat + "|" + Mathf.RoundToInt(area);
            if (killBigLogged.Add(key))
                Log("BIG " + (killBigDumpOnly ? "list" : "kill") + " name=" + r.gameObject.name + " type=" + r.GetType().Name
                    + " mat=" + mat + " col=" + F(col.r) + "/" + F(col.g) + "/" + F(col.b) + "/" + F(col.a)
                    + " rect=" + Mathf.RoundToInt(x0) + "," + Mathf.RoundToInt(y0) + "," + Mathf.RoundToInt(x1) + "," + Mathf.RoundToInt(y1)
                    + " area=" + Mathf.RoundToInt(area)
                    + " ws=" + F(b.size.x) + "x" + F(b.size.y) + " pos=" + F(c0.x) + "," + F(c0.y) + "," + F(c0.z));
            if (!killBigDumpOnly) r.enabled = false;
            hit++;
        }
        if (hit > 0 && killBigLogged.Count < 60) { }
    }

    // killobj / offcomp：按名字子串关 GameObject（SetActive(false)），或按组件类型名关 Behaviour（enabled=false，
    //   每帧重申一次，防止游戏自己重开）。用来逐个排除"屏幕大色块"的嫌疑人。
    void ApplyKillObj()
    {
        if (killObjCache == null && killObj.Count > 0)
        {
            killObjCache = new List<GameObject>();
            foreach (GameObject go in Resources.FindObjectsOfTypeAll<GameObject>())
            {
                if (go == null || !go.scene.IsValid()) continue;
                foreach (string s0 in killObj)
                {
                    if (go.name.IndexOf(s0, StringComparison.OrdinalIgnoreCase) >= 0)
                    {
                        killObjCache.Add(go);
                        if (killObjLogged.Add(go.name)) Log("KILLOBJ " + go.name + " active=" + go.activeSelf);
                        break;
                    }
                }
            }
        }
        if (killObjCache != null)
            foreach (GameObject go in killObjCache) if (go != null && go.activeSelf) go.SetActive(false);

        if (offCompCache == null && offComp.Count > 0)
        {
            offCompCache = new List<Behaviour>();
            foreach (Behaviour bh in Resources.FindObjectsOfTypeAll<Behaviour>())
            {
                if (bh == null) continue;
                if (!bh.gameObject.scene.IsValid()) continue;
                string tn = bh.GetType().Name;
                foreach (string s0 in offComp)
                {
                    if (tn.IndexOf(s0, StringComparison.OrdinalIgnoreCase) >= 0)
                    {
                        offCompCache.Add(bh);
                        if (killObjLogged.Add(tn + "|" + bh.gameObject.name)) Log("OFFCOMP " + tn + " on " + bh.gameObject.name);
                        break;
                    }
                }
            }
        }
        if (offCompCache != null)
            foreach (Behaviour bh in offCompCache) if (bh != null && bh.enabled) bh.enabled = false;
    }

    void ForceKillBg()
    {
        if (killBgCount > 40) return;
        Camera[] cams = Camera.allCameras;
        for (int ci = 0; ci < cams.Length; ci++)
        {
            Camera c = cams[ci];
            if (c == null) continue;
            if (c.name.IndexOf("BG", StringComparison.OrdinalIgnoreCase) < 0 &&
                c.name.IndexOf("Camera", StringComparison.OrdinalIgnoreCase) < 0) continue;
            Renderer[] rrs = c.GetComponentsInChildren<Renderer>(true);
            for (int i = 0; i < rrs.Length; i++)
            {
                Renderer rr = rrs[i];
                if (rr == null || !rr.enabled) continue;
                string nm = rr.name.ToLowerInvariant();
                bool hit = nm.IndexOf("lofi") >= 0;
                if (killFlash && nm.IndexOf("flash") >= 0) hit = true;
                if (killQuad && (nm.IndexOf("quad") >= 0 || nm.IndexOf("bgbar") >= 0)) hit = true;
                if (hit)
                {
                    rr.enabled = false;
                    if (killBgCount < 40) { Log("killbg: off " + rr.name + " (" + rr.GetType().Name + ") on " + c.name); killBgCount++; }
                }
            }
        }
    }
    void ForceNoFilter()
    {
        DumpFilterOrder();
        if (orderDump) DumpCmpMats();
        Camera[] cams = Camera.allCameras;
        for (int ci = 0; ci < cams.Length; ci++)
        {
            Camera c = cams[ci];
            if (c == null) continue;
            MonoBehaviour[] comps = c.GetComponents<MonoBehaviour>();
            for (int i = 0; i < comps.Length; i++)
            {
                MonoBehaviour mb = comps[i];
                if (mb == null || !mb.enabled) continue;
                string tn = mb.GetType().Name;
                string fn = mb.GetType().FullName ?? "";
                bool isFilter = fn.IndexOf("CameraFilterPack", StringComparison.OrdinalIgnoreCase) >= 0
                              || tn.IndexOf("FallingPetals", StringComparison.OrdinalIgnoreCase) >= 0
                              || tn.IndexOf("PolarScreen", StringComparison.OrdinalIgnoreCase) >= 0;
                if (!isFilter) continue;
                if (delFilter.Length > 0 && tn.IndexOf(delFilter, StringComparison.OrdinalIgnoreCase) < 0) continue;
                if (filterOffCount < 20) Log("nofilter: off " + tn + " on cam " + c.name);
                mb.enabled = false;
                filterOffCount++;
            }
        }
    }

    static int frameN = 0;
    static int retries = 0;

    void HideUmm()
    {
        int hidden = 0;
        UnityEngine.Object[] all = Resources.FindObjectsOfTypeAll(typeof(GameObject));
        if (nohud && !loggedHudNames)
        {
            loggedHudNames = true;
            int n = 0;
            for (int i = 0; i < all.Length && n < 40; i++)
            {
                GameObject g = all[i] as GameObject;
                if (g == null || !g.activeInHierarchy) continue;
                Component[] cs = g.GetComponents<Component>();
                bool hasCanvas = false;
                for (int k = 0; k < cs.Length; k++) if (cs[k] is Canvas) { hasCanvas = true; break; }
                if (!hasCanvas) continue;
                Log("HUD canvas: " + g.name);
                n++;
            }
        }
        for (int i = 0; i < all.Length; i++)
        {
            GameObject go = all[i] as GameObject;
            if (go == null) continue;
            string nm = go.name;
            // RDC.noHud 只关游戏自带 Canvas；实测 UMM/Jipper 的 KeyViewer 与 BPM/KPS 面板
            // 会重新显示（见 t52 原版截图）。这里按对象名关掉这些 Mod HUD，不碰谱面 scrHUDText。
            bool isUmm =
                nm.IndexOf("Mod Manager", StringComparison.OrdinalIgnoreCase) >= 0 ||
                nm.IndexOf("UnityModManager", StringComparison.OrdinalIgnoreCase) >= 0 ||
                // 6.336：UMM 的 blocking UI 是一个常驻全屏黑罩（alpha≈0.285），
                // 之前未按名关闭，导致所有原版帧被整屏压暗 ×0.715（见 render.inl §38 / 6.307）。
                // 它不属于游戏画面，取帧前必须关掉，否则基线不是原版真值。
                nm.IndexOf("blocking", StringComparison.OrdinalIgnoreCase) >= 0;
            bool isModHud =
                nm.IndexOf("Jipper", StringComparison.OrdinalIgnoreCase) >= 0 ||
                nm.IndexOf("KeyViewer", StringComparison.OrdinalIgnoreCase) >= 0 ||
                nm.IndexOf("KeyView", StringComparison.OrdinalIgnoreCase) >= 0 ||
                nm.IndexOf("Overlayer", StringComparison.OrdinalIgnoreCase) >= 0;
            // 游戏自带 judgment/状态 HUD 在 editor autoplay 下不受 hideGameplayUI 控制，按常见根名补关。
            bool isGameHud =
                nm.IndexOf("Judgement", StringComparison.OrdinalIgnoreCase) >= 0 ||
                nm.IndexOf("Judgment", StringComparison.OrdinalIgnoreCase) >= 0 ||
                nm.IndexOf("Progress", StringComparison.OrdinalIgnoreCase) >= 0 ||
                nm.IndexOf("BPM", StringComparison.OrdinalIgnoreCase) >= 0 ||
                nm.IndexOf("TimingScale", StringComparison.OrdinalIgnoreCase) >= 0 ||
                nm.IndexOf("Attempt", StringComparison.OrdinalIgnoreCase) >= 0;
            bool isDecoImg =
                nm.EndsWith(".png", StringComparison.OrdinalIgnoreCase) ||
                nm.EndsWith(".jpg", StringComparison.OrdinalIgnoreCase);
            if (isUmm || isModHud || (isGameHud && !isDecoImg))
            {
                if (go.activeSelf)
                {
                    go.SetActive(false);
                    hidden++;
                    if (hidden <= 8) Log("hid HUD obj: " + nm);
                }
            }
        }
        if (hidden > 0) Log("hid UMM/HUD objects(late): " + hidden);
    }

    void OnApplicationQuit()
    {
        // 逐帧 CSV 必须在这里关：Application.Quit 之后进程结束，没 Close 的 StreamWriter
        // 会留下「文件长度 0 / 尾部截断」的假象（实测 temp\offline_test2 的四个 csv）
        if (fdFrames != null) { FlushFrameDump(); }
        if (prefsSaved)
        {
            try
            {
                Persistence.hideEditorUIDuringAutoplay = origHideEditorUI;
                Persistence.hideGameplayUIDuringAutoplay = origHideGameplayUI;
                Log("restored editor UI prefs on quit");
            }
            catch { }
        }
    }

    static bool HasPlanetName(string s)
    {
        if (string.IsNullOrEmpty(s)) return false;
        if (s.IndexOf("planet", StringComparison.OrdinalIgnoreCase) >= 0) return true;
        // 行星组件树里还有一批名字不带 planet 的：Pivot(枢轴点及其 Glow 子物)、bottomglow_E2(脚下白光)、
        // white-planet-pixel 已含 planet。这些在 dumpall 里 parent=Pivot，必须一起剪。
        if (s.IndexOf("pivot", StringComparison.OrdinalIgnoreCase) >= 0) return true;
        if (s.IndexOf("bottomglow", StringComparison.OrdinalIgnoreCase) >= 0) return true;
        return false;
    }

    // 沿父链向上 8 层查名字（行星的渲染器常常挂在中性命名的子物体上）
    static bool HierarchyHasPlanet(Transform t)
    {
        int depth = 0;
        while (t != null && depth < 8)
        {
            if (HasPlanetName(t.name)) return true;
            t = t.parent;
            depth++;
        }
        return false;
    }

    bool MatchAblate(string sprite, string tag)
    {
        for (int i = 0; i < ablate.Count; i++)
        {
            string a = ablate[i];
            if (a.Length == 0) continue;
            if (ablateExact)
            {
                // 精确 tag 匹配：避免 "4_5" 命中 "4_50/4_56/4_58" 一类子串误伤
                if (tag != null && string.Equals(tag, a, StringComparison.OrdinalIgnoreCase)) return true;
                continue;
            }
            if (sprite != null && sprite.IndexOf(a, StringComparison.OrdinalIgnoreCase) >= 0) return true;
            if (tag != null && tag.IndexOf(a, StringComparison.OrdinalIgnoreCase) >= 0) return true;
        }
        return false;
    }

    int ApplyAblation()
    {
        // 消融必须可归因：记录每个被关掉/涂色的对象（sprite 名 + 屏幕面积 + 层级），
        // 否则「关掉 X 后画面变了」无法排除「顺带关了别的」
        List<string> ablHits = new List<string>();
        if (killGlow)
        {
            SpriteRenderer[] ag = Resources.FindObjectsOfTypeAll<SpriteRenderer>();
            int zc = 0;
            for (int q = 0; q < ag.Length; q++)
            {
                SpriteRenderer s0 = ag[q];
                if (s0 == null || s0.gameObject == null) continue;
                string nm = s0.gameObject.name;
                if (nm.IndexOf("topGlow", StringComparison.OrdinalIgnoreCase) >= 0 ||
                    nm.IndexOf("bottomGlow", StringComparison.OrdinalIgnoreCase) >= 0)
                { if (s0.enabled) { s0.enabled = false; zc++; } }
            }
            Log("killglow disabled " + zc + " glow sprites");
            return zc;
        }
        if (killSprite)
        {
            SpriteRenderer[] asx = Resources.FindObjectsOfTypeAll<SpriteRenderer>();
            int zs = 0;
            for (int q = 0; q < asx.Length; q++)
            { SpriteRenderer s0 = asx[q]; if (s0 == null) continue; if (s0.enabled) { s0.enabled = false; zs++; } }
            Log("killsprite disabled " + zs + " sprite renderers");
            return zs;
        }
        if (noPart) { ParticleSystemRenderer[] allPR = Resources.FindObjectsOfTypeAll<ParticleSystemRenderer>(); int zz = 0; for (int q = 0; q < allPR.Length; q++) { ParticleSystemRenderer pr0 = allPR[q]; if (pr0 == null) continue; if (pr0.enabled) { pr0.enabled = false; zz++; } } Log("nopart disabled " + zz + " particle renderers"); return zz; }
        if (noSprite) { SpriteRenderer[] allSR = Resources.FindObjectsOfTypeAll<SpriteRenderer>(); int z = 0; for (int q = 0; q < allSR.Length; q++) { SpriteRenderer sr0 = allSR[q]; if (sr0 == null) continue; Color c0 = sr0.color; if (c0.a > 0f) { sr0.color = new Color(c0.r, c0.g, c0.b, 0f); z++; } } Log("nosprite zeroed " + z + " sprite renderers"); return z; }
        scrDecorationManager dm = scrDecorationManager.instance;
        if (dm == null || dm.allDecorations == null) return 0;
        int n = 0;
        for (int i = 0; i < dm.allDecorations.Count; i++)
        {
            scrVisualDecoration v = dm.allDecorations[i] as scrVisualDecoration;
            if (v == null || v.spriteRenderer == null) continue;
            string sp = (v.spriteRenderer.sprite != null) ? v.spriteRenderer.sprite.name : "";
            if (sp.Length == 0 && v.spriteRenderer.sprite != null && v.spriteRenderer.sprite.texture != null)
                sp = v.spriteRenderer.sprite.texture.name;   // 6.179：空 sprite 名用贴图名兜底
            if (!MatchAblate(sp, v.decorationTag)) continue;
            if (paintMode) { v.spriteRenderer.color = new Color(1f, 0f, 1f, 1f); n++; ablHits.Add(DecoDesc(v.spriteRenderer, sp, v.decorationTag)); continue; }
            if (v.spriteRenderer.enabled) { v.spriteRenderer.enabled = false; n++; ablHits.Add(DecoDesc(v.spriteRenderer, sp, v.decorationTag)); }
        }
        if (n > 0 || paintMode) Log("ablated docs=" + ablHits.Count + " paint=" + paintMode);
        // killdeco：整类关掉装饰（scrDecorationManager 里全部 visual/object 装饰，含其子粒子），
        // 用来做「轨道+相机」这一档。按名字/层一个个列不现实：本谱 250 个装饰分布在 Bg/Default 两层，
        // 只按层关会漏掉 Default 的那 46 个。
        if (killDeco)
        {
            try
            {
                scrDecorationManager dm2 = scrDecorationManager.instance;
                int nd = 0;
                if (dm2 != null && dm2.allDecorations != null)
                {
                    for (int i = 0; i < dm2.allDecorations.Count; i++)
                    {
                        scrDecoration d2 = dm2.allDecorations[i];
                        if (d2 == null) continue;
                        SpriteRenderer[] srs2 = d2.GetComponentsInChildren<SpriteRenderer>(true);
                        for (int k = 0; k < srs2.Length; k++) { if (srs2[k] != null && srs2[k].enabled) { srs2[k].enabled = false; nd++; } }
                        ParticleSystemRenderer[] prs2 = d2.GetComponentsInChildren<ParticleSystemRenderer>(true);
                        for (int k = 0; k < prs2.Length; k++) { if (prs2[k] != null && prs2[k].enabled) { prs2[k].enabled = false; nd++; } }
                    }
                }
                if (nd > 0 && ablateLogCount < 5) { Log("killdeco disabled renderers=" + nd); ablateLogCount++; }
            }
            catch (Exception e2) { if (ablateLogCount < 2) Log("killdeco fail " + e2.Message); }
        }
        // ablateany：不限装饰表，扫全场景 SpriteRenderer（含粒子系统的渲染器），按 sprite/自身/父级名字匹配
        if (ablateAny)
        {
            SpriteRenderer[] all = Resources.FindObjectsOfTypeAll<SpriteRenderer>();
            for (int i = 0; i < all.Length; i++)
            {
                SpriteRenderer r = all[i];
                if (r == null || !r.enabled) continue;
                if (r.gameObject == null || !r.gameObject.activeInHierarchy) continue;
                string sp = (r.sprite != null) ? r.sprite.name : "";
                // 6.179：装饰的 sprite.name 经常是空的（此前 probe 输出全是 "Bg/-24950"），
                //   真正能认的是贴图名（sira-Gradient.png 一类）。这里把 texture.name 也算进匹配键。
                string tn = (r.sprite != null && r.sprite.texture != null) ? r.sprite.texture.name : "";
                string gn = r.gameObject.name;
                string pn = (r.transform.parent != null) ? r.transform.parent.name : "";
                if (!MatchAblate(sp, gn) && !MatchAblate("", pn) && !MatchAblate(tn, null)) continue;
                if (paintMode) { r.color = new Color(1f, 0f, 1f, 1f); n++; ablHits.Add(DecoDesc(r, sp, gn)); }
                else { r.enabled = false; n++; ablHits.Add(DecoDesc(r, sp, gn)); }
            }
            Log("ablated any-sprite total=" + ablHits.Count + " paint=" + paintMode);
        }
        // 6.183：按 sortingLayerName 整层关。用于「把 1006 个装饰一刀切两半」的二分归因。
        if (ablateLayer.Count > 0)
        {
            SpriteRenderer[] allL = Resources.FindObjectsOfTypeAll<SpriteRenderer>();
            int nh = 0;
            for (int i = 0; i < allL.Length; i++)
            {
                SpriteRenderer r = allL[i];
                if (r == null || !r.enabled) continue;
                if (r.gameObject == null || !r.gameObject.activeInHierarchy) continue;
                string sln = r.sortingLayerName ?? "";
                bool hitL = false;
                for (int j = 0; j < ablateLayer.Count; j++)
                {
                    if (string.Equals(sln, ablateLayer[j], StringComparison.OrdinalIgnoreCase)) { hitL = true; break; }
                }
                if (!hitL) continue;
                if (paintMode) { r.color = new Color(1f, 0f, 1f, 1f); }
                else { r.enabled = false; }
                nh++;
            }
            string names = "";
            for (int j = 0; j < ablateLayer.Count; j++) names += (j > 0 ? "," : "") + ablateLayer[j];
            Log("ablated layer hits=" + nh + " layers=[" + names + "] paint=" + paintMode);
        }
        // hidetex：按贴图文件名子串关渲染器（装饰的 sprite 名是空的，只有 texture 名可认）
        if (hideTex.Count > 0)
        {
            SpriteRenderer[] allt = Resources.FindObjectsOfTypeAll<SpriteRenderer>();
            for (int i = 0; i < allt.Length; i++)
            {
                SpriteRenderer r = allt[i];
                if (r == null || !r.enabled) continue;
                if (r.gameObject == null || !r.gameObject.activeInHierarchy) continue;
                string tn = (r.sprite != null && r.sprite.texture != null) ? r.sprite.texture.name : "";
                if (tn.Length == 0) continue;
                bool hit = false;
                for (int j = 0; j < hideTex.Count; j++)
                {
                    if (hideTex[j].Length > 0 && tn.IndexOf(hideTex[j], StringComparison.OrdinalIgnoreCase) >= 0) { hit = true; break; }
                }
                if (!hit) continue;
                r.enabled = false; n++;
                ablHits.Add(DecoDesc(r, tn, "hidetex"));
            }
            Log("hidetex total=" + ablHits.Count + " keys=" + string.Join(",", hideTex.ToArray()));
        }
        // 6.184：killmesh —— 只关 MeshRenderer（不动 SpriteRenderer）。
        //   层二分（Bg 393 / Default 114）都动不了 86.5 的亮场，但 killall（sprite+mesh）能全黑，
        //   说明亮场要么在 MeshRenderer 装饰上（scrDecoration.cs:169-185 带遮罩/裁切的装饰走 meshRenderer），
        //   要么在两层的重复副本上。先用这一刀把 MeshRenderer 排除或定罪。
        if (killMesh)
        {
            MeshRenderer[] mrs2 = Resources.FindObjectsOfTypeAll<MeshRenderer>();
            int nh2 = 0;
            for (int i = 0; i < mrs2.Length; i++)
            {
                MeshRenderer r = mrs2[i];
                if (r == null || !r.enabled) continue;
                if (r.gameObject == null || !r.gameObject.activeInHierarchy) continue;
                r.enabled = false; nh2++;
            }
            Log("killmesh hits=" + nh2);
        }
        // 6.184b：meshlist / killmeshfilter —— 16415 个 MeshRenderer 全关会让 86.5 全黑，
        //   但那一刀同时把 16410 块砖也关了，等于什么都没定位。必须先看 MeshRenderer 的构成，
        //   再只关「不是砖」的那一小撮（砖的 GameObject 名一般是 tile 前缀，需实测确认）。
        if (meshList || meshFilter.Count > 0)
        {
            MeshRenderer[] mrs3 = Resources.FindObjectsOfTypeAll<MeshRenderer>();
            var hist = new Dictionary<string, int>();
            int nh3 = 0;
            for (int i = 0; i < mrs3.Length; i++)
            {
                MeshRenderer r = mrs3[i];
                if (r == null || !r.enabled) continue;
                if (r.gameObject == null || !r.gameObject.activeInHierarchy) continue;
                string gn3 = r.gameObject.name ?? "-";
                string pn3 = (r.transform.parent != null) ? (r.transform.parent.name ?? "-") : "-";
                string key = gn3 + "|" + pn3;
                if (meshList)
                {
                    int c0;
                    hist.TryGetValue(key, out c0);
                    if (hist.Count < 400 || c0 > 0) hist[key] = c0 + 1;
                }
                bool hit3 = false;
                for (int j = 0; j < meshFilter.Count; j++)
                {
                    string f3 = meshFilter[j];
                    if (f3.Length == 0) continue;
                    if (gn3.IndexOf(f3, StringComparison.OrdinalIgnoreCase) >= 0 ||
                        pn3.IndexOf(f3, StringComparison.OrdinalIgnoreCase) >= 0) { hit3 = true; break; }
                }
                if (!hit3) continue;
                r.enabled = false; nh3++;
            }
            if (meshFilter.Count > 0) Log("killmeshfilter hits=" + nh3);
            if (meshList)
            {
                var items = new List<KeyValuePair<string, int>>(hist);
                items.Sort(delegate (KeyValuePair<string, int> a, KeyValuePair<string, int> b) { return b.Value - a.Value; });
                StringBuilder sbh = new StringBuilder();
                int lim = Math.Min(30, items.Count);
                for (int i = 0; i < lim; i++) sbh.Append("\n  ").Append(items[i].Value).Append("\t").Append(items[i].Key);
                Log("meshlist distinct=" + items.Count + sbh.ToString());
            }
        }
        // killall：关掉场景里所有 SpriteRenderer + MeshRenderer，看"剩下的画面"由谁画
        if (killAll)
        {
            SpriteRenderer[] srs = Resources.FindObjectsOfTypeAll<SpriteRenderer>();
            for (int i = 0; i < srs.Length; i++)
            {
                SpriteRenderer r = srs[i];
                if (r == null || !r.enabled) continue;
                if (r.gameObject == null || !r.gameObject.activeInHierarchy) continue;
                r.enabled = false; n++;
            }
            MeshRenderer[] mrs = Resources.FindObjectsOfTypeAll<MeshRenderer>();
            for (int i = 0; i < mrs.Length; i++)
            {
                MeshRenderer r = mrs[i];
                if (r == null || !r.enabled) continue;
                if (r.gameObject == null || !r.gameObject.activeInHierarchy) continue;
                r.enabled = false; n++;
            }
        }

        // noplanet：关掉行星本体/外发光/拖尾/环。
        // 第一版只按「自身名/父名/sprite 名含 planet」匹配，实测漏了 bottomglow_E2
        // （go=Glow, parent=Pivot, sprite=bottomglow_E2 —— 三个名字都不含 planet），
        // 行星消失了但脚下那团白光还在。现在改成沿父链向上找 8 层，任何一层命中
        // planet/pivot/bottomglow 就整棵剪掉，并覆盖 TrailRenderer/LineRenderer（拖尾线）。
        if (noPlanet)
        {
            Renderer[] allr = Resources.FindObjectsOfTypeAll<Renderer>();
            for (int i = 0; i < allr.Length; i++)
            {
                Renderer r = allr[i];
                if (r == null || !r.enabled) continue;
                GameObject g = r.gameObject;
                if (g == null || !g.activeInHierarchy) continue;
                SpriteRenderer sr = r as SpriteRenderer;
                string sp = (sr != null && sr.sprite != null) ? sr.sprite.name : "";
                if (!HasPlanetName(sp) && !HierarchyHasPlanet(r.transform)) continue;
                r.enabled = false; n++;
            }
        }

        // ablateso：按 sortingOrder 关任意 SpriteRenderer（粒子装饰的唯一抓手，它们 go 名统一叫 sprite）
        if (ablateSo.Count > 0)
        {
            SpriteRenderer[] all2 = Resources.FindObjectsOfTypeAll<SpriteRenderer>();
            for (int i = 0; i < all2.Length; i++)
            {
                SpriteRenderer r = all2[i];
                if (r == null || !r.enabled) continue;
                if (r.gameObject == null || !r.gameObject.activeInHierarchy) continue;
                if (!ablateSo.Contains(r.sortingOrder)) continue;
                if (paintMode) { r.color = new Color(1f, 0f, 1f, 1f); n++; ablHits.Add(DecoDesc(r, (r.sprite != null ? r.sprite.name : ""), "so=" + r.sortingOrder)); }
                else { r.enabled = false; n++; ablHits.Add(DecoDesc(r, (r.sprite != null ? r.sprite.name : ""), "so=" + r.sortingOrder)); }
            }
        }
        // paintcov：按屏幕覆盖百分比批量处理，二分「铺满整屏的那一层」
        if (paintCov > 0f)
        {
            Camera camc = PickCam();
            float maxPct = -1f; int nCov = 0;
            SpriteRenderer[] allc = Resources.FindObjectsOfTypeAll<SpriteRenderer>();
            for (int i = 0; i < allc.Length; i++)
            {
                SpriteRenderer r = allc[i];
                if (r == null || !r.enabled) continue;
                if (r.gameObject == null || !r.gameObject.activeInHierarchy) continue;
                if (camc == null) continue;
                Vector3 c0 = r.bounds.center; Vector3 e = r.bounds.extents;
                Vector3 a = camc.WorldToScreenPoint(c0 + new Vector3(-e.x, -e.y, 0f));
                Vector3 b = camc.WorldToScreenPoint(c0 + new Vector3(e.x, e.y, 0f));
                float pct = Math.Abs(b.x - a.x) * Math.Abs(b.y - a.y) / Math.Max(1f, (float)(Screen.width * Screen.height)) * 100f;
                if (pct < paintCov) continue;
                if (pct > maxPct) maxPct = pct;
                nCov++;
                if (paintMode) r.color = new Color(1f, 0f, 1f, 1f);
                else r.enabled = false;
                n++; ablHits.Add(DecoDesc(r, (r.sprite != null ? r.sprite.name : ""), "cov"));
            }
            Log("paintcov thr=" + F(paintCov) + "% hits=" + nCov + " maxpct=" + F(maxPct) + " cam=" + (camc != null) + " paint=" + paintMode);
        }
        // probe=x,y：把「覆盖该屏幕点」的所有 SpriteRenderer 列出来（含颜色/alpha/层级），直接回答「谁画了这个像素」
        if (probeX >= 0f && (probeT < 0.0 || (!probeDone && Math.Abs(FrameDriver.vNow - probeT) <= 1.0 / 60.0 + 1e-6)))
        {
            probeDone = true;
            Camera cp = PickCam();
            SpriteRenderer[] allp = Resources.FindObjectsOfTypeAll<SpriteRenderer>();
            StringBuilder sb = new StringBuilder();
            int cnt = 0;
            for (int i = 0; i < allp.Length; i++)
            {
                SpriteRenderer r = allp[i];
                if (r == null || !r.enabled) continue;
                if (r.gameObject == null || !r.gameObject.activeInHierarchy) continue;
                if (cp == null) continue;
                Vector3 c0 = r.bounds.center; Vector3 e = r.bounds.extents;
                Vector3 a = cp.WorldToScreenPoint(c0 + new Vector3(-e.x, -e.y, 0f));
                Vector3 b = cp.WorldToScreenPoint(c0 + new Vector3(e.x, e.y, 0f));
                float l = Math.Min(a.x, b.x), rr = Math.Max(a.x, b.x);
                float bo = Math.Min(a.y, b.y), t = Math.Max(a.y, b.y);
                if (probeX < l || probeX > rr || probeY < bo || probeY > t) continue;
                float pct = (rr - l) * (t - bo) / Math.Max(1f, (float)(Screen.width * Screen.height)) * 100f;
                hitsP.Add(r);
                sb.Append(DecoDesc(r, (r.sprite != null ? r.sprite.name : ""), "probe")).Append('\n');
                sb.Append("   rect=").Append(F(l)).Append(',').Append(F(bo)).Append(',').Append(F(rr)).Append(',').Append(F(t))
                  .Append(" cov=").Append(F(pct)).Append("%\n");
                // 6.151：加贴图名/材质名/材质色/父节点/实际缩放 —— 用来把「雾」锁到具体资源文件
                string tex = (r.sprite != null && r.sprite.texture != null) ? r.sprite.texture.name : "-";
                string matn = (r.sharedMaterial != null) ? r.sharedMaterial.name : "-";
                string matcol = "-";
                if (r.sharedMaterial != null && r.sharedMaterial.HasProperty("_Color"))
                {
                    Color mc = r.sharedMaterial.GetColor("_Color");
                    matcol = F(mc.r) + "/" + F(mc.g) + "/" + F(mc.b) + "/" + F(mc.a);
                }
                string pp = (r.transform.parent != null) ? r.transform.parent.name : "-";
                sb.Append("   tex=").Append(tex).Append(" mat=").Append(matn).Append(" matcol=").Append(matcol)
                  .Append(" parent=").Append(pp)
                  .Append(" lossy=").Append(F(r.transform.lossyScale.x)).Append("x").Append(F(r.transform.lossyScale.y))
                  .Append(" local=").Append(F(r.transform.localScale.x)).Append("x").Append(F(r.transform.localScale.y))
                  .Append(" rot=").Append(F(r.transform.eulerAngles.z))
                  .Append(" psc=").Append(r.transform.parent != null ? F(r.transform.parent.localScale.x) + "x" + F(r.transform.parent.localScale.y) : "-")
                  .Append(" gsc=").Append((r.transform.parent != null && r.transform.parent.parent != null) ? F(r.transform.parent.parent.localScale.x) + "x" + F(r.transform.parent.parent.localScale.y) : "-")
                  .Append(" ssz=").Append(r.sprite != null ? F(r.sprite.bounds.size.x) + "x" + F(r.sprite.bounds.size.y) : "-")
                  .Append(" en=").Append(r.enabled ? "1" : "0")
                  .Append(" act=").Append(r.gameObject.activeInHierarchy ? "1" : "0")
                  .Append(" col=").Append(r.color.a.ToString("0.000"))
                  .Append('\n');
                cnt++;
            }
            // 稳定排序：sortingLayer 名 → sortingOrder → sprite 名 → 实例 id，保证多次 run 的编号一致，
            // 这样才能用 probeidx=a:b 对「第 n 个覆盖该点的渲染器」做二分
            hitsP.Sort(delegate (SpriteRenderer x, SpriteRenderer y)
            {
                int c = string.CompareOrdinal(x.sortingLayerName, y.sortingLayerName);
                if (c != 0) return c;
                if (x.sortingOrder != y.sortingOrder) return x.sortingOrder - y.sortingOrder;
                c = string.CompareOrdinal(x.sprite != null ? x.sprite.name : "", y.sprite != null ? y.sprite.name : "");
                if (c != 0) return c;
                return x.GetInstanceID() - y.GetInstanceID();
            });
            StringBuilder sb2 = new StringBuilder();
            sb2.Append("# probe sorted ").Append(hitsP.Count).Append(" at ").Append(F(probeX)).Append(',').Append(F(probeY)).Append('\n');
            for (int i = 0; i < hitsP.Count; i++)
            {
                sb2.Append(i).Append('\t').Append(DecoDesc(hitsP[i], (hitsP[i].sprite != null ? hitsP[i].sprite.name : ""), "idx")).Append('\n');
                if (probeIdxMin >= 0 && i >= probeIdxMin && i <= probeIdxMax)
                {
                    if (paintMode) hitsP[i].color = new Color(1f, 0f, 1f, 1f);
                    else hitsP[i].enabled = false;
                    n++;
                }
            }
            if (probeIdxMin >= 0) Log("probeidx applied " + probeIdxMin + ".." + probeIdxMax + " of " + hitsP.Count + " paint=" + paintMode);
            try
            {
                File.WriteAllText(Path.Combine(outdir, "probe_sorted_" + DateTime.Now.ToString("HHmmss") + ".txt"), sb2.ToString());
            }
            catch (Exception e) { Log("probe sorted dump failed: " + e.Message); }
            try
            {
                File.WriteAllText(Path.Combine(outdir, "probe_" + F(probeX) + "_" + F(probeY) + "_" + DateTime.Now.ToString("HHmmss") + ".txt"),
                    "# probe hits " + cnt + " at " + F(probeX) + "," + F(probeY) + "\n" + sb.ToString());
            }
            catch (Exception e) { Log("probe dump failed: " + e.Message); }
            Log("probe hits=" + cnt + " at " + F(probeX) + "," + F(probeY));
        }
        if (ablHits.Count > 0 && paintCov > 0f)
        {
            Log("paintcov hits=" + ablHits.Count + " thr=" + F(paintCov) + "% paint=" + paintMode);
        }
        if (ablHits.Count > 0)
        {
            try
            {
                StringBuilder sb = new StringBuilder();
                sb.Append("# ablate hits ").Append(ablHits.Count).Append("  probe t=").Append(F(Time.time)).Append('\n');
                for (int i = 0; i < ablHits.Count; i++) sb.Append(ablHits[i]).Append('\n');
                File.WriteAllText(Path.Combine(outdir, "ablate_hits_" + DateTime.Now.ToString("HHmmss") + ".txt"), sb.ToString());
            }
            catch (Exception e) { Log("ablate hits dump failed: " + e.Message); }
        }
        return n;
    }

    // 消融命中的一行描述：sprite | 屏幕面积 | 屏幕占比 | 层级/透明度 —— 用来确认「关掉的到底是谁」
    string DecoDesc(SpriteRenderer r, string sp, string tag)
    {
        Camera cam = PickCam();
        float area = 0f, pct = 0f;
        int sl = 0, so = 0;
        if (cam != null && r != null)
        {
            Vector3 c0 = r.bounds.center; Vector3 e = r.bounds.extents;
            Vector3 a = cam.WorldToScreenPoint(c0 + new Vector3(-e.x, -e.y, 0f));
            Vector3 b = cam.WorldToScreenPoint(c0 + new Vector3(e.x, e.y, 0f));
            area = Math.Abs(b.x - a.x) * Math.Abs(b.y - a.y);
            pct = area / Math.Max(1f, (float)(Screen.width * Screen.height)) * 100f;
        }
        if (r != null) { sl = r.sortingOrder; }
        string layer = (r != null && r.sortingLayerName != null) ? r.sortingLayerName : "-";
        string col = (r != null) ? (F(r.color.r) + "/" + F(r.color.g) + "/" + F(r.color.b) + "/" + F(r.color.a)) : "-";
        string go = (r != null && r.gameObject != null) ? r.gameObject.name : "-";
        // 6.179：贴图名往往才是唯一可辨认的身份（sprite.name / go.name 都是本地化 key），必须打出来
        string tex = (r != null && r.sprite != null && r.sprite.texture != null) ? r.sprite.texture.name : "-";
        // 6.182：把 localScale 打出来。谱面里 307/334 个装饰某一轴 scale=0，
        //   scrDecoration.cs:298-302 SetScale 直接把 0 乘进 pivotTrans.localScale ⇒ 原版也是零尺寸。
        //   但 86.5 屏心有 1054 个 sprite 命中，必须确认这些到底是不是「非零尺寸」的那批。
        string ls = (r != null && r.transform != null)
                        ? (r.transform.localScale.x.ToString("0.###") + "/" + r.transform.localScale.y.ToString("0.###"))
                        : "-";
        // 6.182e：真正的尺寸在父节点 pivotTrans（scrDecoration.cs:302 写的是 pivotTrans.localScale），
        //   SpriteRenderer 自身恒为 1/1，所以必须把父节点的 localScale 也打出来，否则等于没量。
        string pls = "-";
        if (r != null && r.transform != null && r.transform.parent != null)
        {
            Vector3 p = r.transform.parent.localScale;
            pls = p.x.ToString("0.##") + "/" + p.y.ToString("0.##");
        }
        return sp + "\t" + F(area) + "\t" + F(pct) + "%\t" + layer + "/" + sl + "\tcolor=" + col
             + "\tls=" + ls + "\tpls=" + pls + "\tgo=" + go + "\ttex=" + tex + "\ttag=" + tag;
    }

    void DumpAll(string path)
    {
        StringBuilder sb = new StringBuilder();
        Camera cam = PickCam();
        sb.Append("# all renderers  screen=").Append(Screen.width).Append("x").Append(Screen.height).Append('\n');
        sb.Append("# kind\tgo\tparent\tsprite\tenabled\talpha\tsortOrder\tscreenRectLBRT\tworldSize\n");
        SpriteRenderer[] all = Resources.FindObjectsOfTypeAll<SpriteRenderer>();
        for (int i = 0; i < all.Length; i++)
        {
            SpriteRenderer r = all[i];
            if (r == null || r.gameObject == null || !r.gameObject.activeInHierarchy) continue;
            Vector2 lb = Vector2.zero, rt = Vector2.zero;
            if (cam != null)
            {
                Vector3 c0 = r.bounds.center; Vector3 e = r.bounds.extents;
                Vector3 a = cam.WorldToScreenPoint(c0 + new Vector3(-e.x, -e.y, 0f));
                Vector3 b = cam.WorldToScreenPoint(c0 + new Vector3(e.x, e.y, 0f));
                lb = new Vector2(Math.Min(a.x, b.x), Math.Min(a.y, b.y));
                rt = new Vector2(Math.Max(a.x, b.x), Math.Max(a.y, b.y));
            }
            sb.Append("SR\t").Append(r.gameObject.name)
              .Append('\t').Append(r.transform.parent != null ? r.transform.parent.name : "-")
              .Append('\t').Append(r.sprite != null ? r.sprite.name : "-")
              .Append('\t').Append(r.enabled ? "1" : "0")
              .Append('\t').Append(F(r.color.a))
              .Append('\t').Append(r.sortingOrder)
              .Append('\t').Append(F(lb.x)).Append(',').Append(F(lb.y)).Append(',').Append(F(rt.x)).Append(',').Append(F(rt.y))
              .Append('\t').Append(F(r.bounds.size.x)).Append('x').Append(F(r.bounds.size.y))
              .Append('\n');
        }
        ParticleSystem[] ps = Resources.FindObjectsOfTypeAll<ParticleSystem>();
        for (int i = 0; i < ps.Length; i++)
        {
            ParticleSystem p = ps[i];
            if (p == null || p.gameObject == null || !p.gameObject.activeInHierarchy) continue;
            string pn = (p.transform.parent != null) ? p.transform.parent.name : "-";
            string spr = "-";
            try { if (p.textureSheetAnimation.enabled || true) { } } catch { }
            sb.Append("PS\t").Append(p.gameObject.name).Append('\t').Append(pn)
              .Append("\t-\t").Append(p.isPlaying ? "1" : "0").Append('\t')
              .Append(F(p.particleCount)).Append("\t0\t-\t-\n");
        }
        File.WriteAllText(path, sb.ToString());
    }

    // uidump=1：把场景里所有 UI Text 的字体/字号/颜色/矩形 dump 出来。
    // 倒计时文字（scrCountdown）是 UnityEngine.UI.Text，不是场景物体；cam.txt 只 dump Image，
    // 所以字号/字体/RectTransform 从这里取（不许按「看起来差不多」猜）。
    void DumpUIText()
    {
        StringBuilder sb = new StringBuilder();
        sb.Append("# ui text dump  screen=").Append(Screen.width).Append('x').Append(Screen.height).Append('\n');
        UnityEngine.UI.Text[] ts = Resources.FindObjectsOfTypeAll<UnityEngine.UI.Text>();
        sb.Append("# n=").Append(ts.Length).Append('\n');
        for (int i = 0; i < ts.Length; i++)
        {
            UnityEngine.UI.Text x = ts[i];
            if (x == null || x.gameObject == null) continue;
            string path = x.gameObject.name;
            Transform p = x.transform.parent;
            while (p != null) { path = p.name + "/" + path; p = p.parent; }
            string s = x.text == null ? "" : x.text.Replace("\r", "\\r").Replace("\n", "\\n").Replace("\t", "\\t");
            Canvas cv = x.canvas;
            RectTransform rt = x.rectTransform;
            sb.Append("TXT\t").Append(x.gameObject.activeInHierarchy ? "1" : "0")
              .Append('\t').Append(x.gameObject.name)
              .Append('\t').Append(path)
              .Append("\ttext=\"").Append(s).Append('"')
              .Append("\tfont=").Append(x.font != null ? x.font.name : "-")
              .Append("\tfontSize=").Append(x.fontSize)
              .Append("\tstyle=").Append(x.fontStyle.ToString())
              .Append("\tcolor=").Append(F(x.color.r)).Append(',').Append(F(x.color.g)).Append(',').Append(F(x.color.b)).Append(',').Append(F(x.color.a))
              .Append("\talign=").Append(x.alignment.ToString())
              .Append("\tlineSpacing=").Append(F(x.lineSpacing))
              .Append("\trich=").Append(x.supportRichText ? "1" : "0")
              .Append("\tbestFit=").Append(x.resizeTextForBestFit ? "1" : "0")
              .Append("\tenabled=").Append(x.enabled ? "1" : "0");
            if (rt != null)
            {
                Vector3[] wc = new Vector3[4];
                rt.GetWorldCorners(wc);
                sb.Append("\tanchPos=").Append(F(rt.anchoredPosition.x)).Append(',').Append(F(rt.anchoredPosition.y))
                  .Append("\tsizeDelta=").Append(F(rt.sizeDelta.x)).Append(',').Append(F(rt.sizeDelta.y))
                  .Append("\tpivot=").Append(F(rt.pivot.x)).Append(',').Append(F(rt.pivot.y))
                  .Append("\tanchorMin=").Append(F(rt.anchorMin.x)).Append(',').Append(F(rt.anchorMin.y))
                  .Append("\tanchorMax=").Append(F(rt.anchorMax.x)).Append(',').Append(F(rt.anchorMax.y))
                  .Append("\tlossyScale=").Append(F(rt.lossyScale.x)).Append(',').Append(F(rt.lossyScale.y))
                  .Append("\tworld=").Append(F(wc[0].x)).Append(',').Append(F(wc[0].y)).Append(',').Append(F(wc[2].x)).Append(',').Append(F(wc[2].y));
            }
            if (cv != null) sb.Append("\tcanvas=").Append(cv.name).Append("\tscaleFactor=").Append(F(cv.scaleFactor)).Append("\tmode=").Append(cv.renderMode.ToString());
            sb.Append('\n');
        }
        File.WriteAllText(Path.Combine(outdir, "uidump.txt"), sb.ToString(), new UTF8Encoding(false));
        Log("dumped ui text -> " + Path.Combine(outdir, "uidump.txt"));
    }

    // ===== 7.1 全量逐帧取证实现（异步缓冲版） =====
    static void AppendF(StringBuilder sb, float v)
    {
        sb.Append(v.ToString("F3", CultureInfo.InvariantCulture));
    }

    internal static void FlushFrameDump()
    {
        lock (dumpLock)
        {
            if (fdFrames == null && dumpThread == null) return;
            try
            {
                dumpStop = true;
                if (dumpWake != null) dumpWake.Set();
                if (dumpThread != null) { dumpThread.Join(60000); dumpThread = null; }
                if (dumpWake != null) { dumpWake.Close(); dumpWake = null; }
                if (fdFrames != null) { fdFrames.Flush(); fdFrames.Close(); fdFrames = null; }
                if (fdTiles != null) { fdTiles.Flush(); fdTiles.Close(); fdTiles = null; }
                if (fdDecos != null) { fdDecos.Flush(); fdDecos.Close(); fdDecos = null; }
                if (fdFilters != null) { fdFilters.Flush(); fdFilters.Close(); fdFilters = null; }
                Log("framedump closed rows=" + fdRows);
            }
            catch (Exception ex) { Log("framedump flush err: " + ex.Message); }
        }
    }

    void OpenFrameDump()
    {
        try { Directory.CreateDirectory(outdir); } catch { }
        var utf8 = new UTF8Encoding(false);
        fdFrames = new StreamWriter(Path.Combine(outdir, "frames.csv"), false, utf8, 262144);
        fdFrames.WriteLine("# n,t,camx,camy,camrot,ortho,zoomSize,sizeTweenTime,userMul,curFloor,state,planetx,planety,playerx,playery,timeScale,capFps,flashTimer,flashDur,camFov");
        fdFrames.Flush();
        fdTiles = new StreamWriter(Path.Combine(outdir, "tiles.csv"), false, utf8, 262144);
        fdTiles.WriteLine("# n,idx,worldx,worldy,rotz,scalex,scaley,sr_r,sr_g,sr_b,sr_a,so,enabled");
        fdTiles.Flush();
        fdDecos = new StreamWriter(Path.Combine(outdir, "decos.csv"), false, utf8, 262144);
        fdDecos.WriteLine("# n,idx,kind,tag,sprite,wx,wy,rotz,scalex,scaley,r,g,b,a,so,enabled");
        fdDecos.Flush();
        fdFilters = new StreamWriter(Path.Combine(outdir, "filters.csv"), false, utf8, 262144);
        fdFilters.WriteLine("# n,comp,enabled,params");
        fdFilters.Flush();

        dumpQueue = new ConcurrentQueue<DumpPacket>();
        dumpPool = new ConcurrentQueue<DumpPacket>();
        for (int i = 0; i < 16; i++) dumpPool.Enqueue(new DumpPacket());
        dumpWake = new AutoResetEvent(false);
        dumpStop = false;
        dumpThread = new Thread(() =>
        {
            var sb = new StringBuilder(262144);
            var ci = CultureInfo.InvariantCulture;
            int writtenRows = 0;
            try
            {
                while (!dumpStop || !dumpQueue.IsEmpty)
                {
                    DumpPacket pkt;
                    if (dumpQueue.TryDequeue(out pkt))
                    {
                        string rowStr = pkt.row.ToString(ci);
                        sb.Length = 0;
                        sb.Append(rowStr).Append(',').Append(pkt.t.ToString("F3", ci)).Append(',');
                        AppendF(sb, pkt.cpx); sb.Append(','); AppendF(sb, pkt.cpy); sb.Append(',');
                        AppendF(sb, pkt.rotz); sb.Append(','); AppendF(sb, pkt.ortho); sb.Append(',');
                        AppendF(sb, pkt.zs); sb.Append(','); AppendF(sb, pkt.stt); sb.Append(',');
                        AppendF(sb, pkt.um); sb.Append(',').Append(pkt.curFl.ToString(ci)).Append(',').Append(pkt.state).Append(',');
                        AppendF(sb, pkt.ppx); sb.Append(','); AppendF(sb, pkt.ppy); sb.Append(',');
                        AppendF(sb, pkt.plx); sb.Append(','); AppendF(sb, pkt.ply); sb.Append(',');
                        AppendF(sb, pkt.ts); sb.Append(',').Append(pkt.capFps.ToString(ci)).Append(',');
                        AppendF(sb, pkt.flashTimer); sb.Append(','); AppendF(sb, pkt.flashDur); sb.Append(',');
                        AppendF(sb, pkt.fov); sb.Append('\n');
                        fdFrames.Write(sb.ToString());

                        if (pkt.tileCount > 0)
                        {
                            sb.Length = 0;
                            for (int i = 0; i < pkt.tileCount; i++)
                            {
                                TileSnap ts = pkt.tiles[i];
                                sb.Append(rowStr).Append(',').Append(ts.idx.ToString(ci)).Append(',');
                                AppendF(sb, ts.x); sb.Append(','); AppendF(sb, ts.y); sb.Append(',');
                                AppendF(sb, ts.rz); sb.Append(','); AppendF(sb, ts.sx); sb.Append(','); AppendF(sb, ts.sy); sb.Append(',');
                                AppendF(sb, ts.r); sb.Append(','); AppendF(sb, ts.g); sb.Append(','); AppendF(sb, ts.b); sb.Append(','); AppendF(sb, ts.a); sb.Append(',');
                                sb.Append(ts.so.ToString(ci)).Append(',').Append(ts.en.ToString(ci)).Append('\n');
                            }
                            fdTiles.Write(sb.ToString());
                        }

                        if (pkt.decoCount > 0 && fdDecoCache != null)
                        {
                            sb.Length = 0;
                            for (int i = 0; i < pkt.decoCount; i++)
                            {
                                DecoSnap ds = pkt.decos[i];
                                DecoCacheEntry ce = fdDecoCache[ds.idx];
                                sb.Append(rowStr).Append(',').Append(ds.idx.ToString(ci)).Append(ce.prefix);
                                if (ds.kind == 0 || ds.kind == 2)
                                {
                                    sb.Append("0,0,0,0,0,0,0,0,0,0,-1\n");
                                }
                                else if (ds.kind == 1)
                                {
                                    AppendF(sb, ds.x); sb.Append(','); AppendF(sb, ds.y); sb.Append(','); AppendF(sb, ds.rz); sb.Append(',');
                                    AppendF(sb, ds.sx); sb.Append(','); AppendF(sb, ds.sy); sb.Append(",0,0,0,0,-1,-1\n");
                                }
                                else
                                {
                                    AppendF(sb, ds.x); sb.Append(','); AppendF(sb, ds.y); sb.Append(','); AppendF(sb, ds.rz); sb.Append(',');
                                    AppendF(sb, ds.sx); sb.Append(','); AppendF(sb, ds.sy); sb.Append(',');
                                    AppendF(sb, ds.r); sb.Append(','); AppendF(sb, ds.g); sb.Append(','); AppendF(sb, ds.b); sb.Append(','); AppendF(sb, ds.a); sb.Append(',');
                                    sb.Append(ds.so.ToString(ci)).Append(',').Append(ds.en == 1 ? '1' : '0').Append('\n');
                                }
                            }
                            fdDecos.Write(sb.ToString());
                        }

                        if (!string.IsNullOrEmpty(pkt.filterBlock))
                        {
                            fdFilters.Write(pkt.filterBlock);
                        }

                        writtenRows++;
                        // 6.644：每帧都 flush。原来 300 行才刷一次，短窗口（几十帧）跑完被
                        //   kill 时缓冲区整块丢掉 —— tiles.csv / frames.csv 变成 0 字节，
                        //   而 r_index.txt 是逐帧 autoFlush 的，于是"有帧号没砖表"。四个 writer
                        //   一次刷几十 KB，代价可忽略。
                        fdFrames.Flush(); fdTiles.Flush(); fdDecos.Flush(); fdFilters.Flush();
                        if (dumpPool.Count < 24) dumpPool.Enqueue(pkt);
                    }
                    else if (!dumpStop)
                    {
                        dumpWake.WaitOne(10);
                    }
                }
            }
            catch (Exception ex) { Log("framedump writer err: " + ex.Message); }
        }) { IsBackground = true };
        dumpThread.Start();
        Log("framedump open dir=" + outdir + " stride=" + fdStride + " tileHalf=" + fdTileHalf);
    }

    void FrameDumpTick()
    {
        scrConductor c = scrConductor.instance;
        if (c == null) return;
        if (!fdGateReady)
        {
            fdGateReady = true;
            double f = (rFps > 0) ? (double)rFps : 60.0;
            fdFrom = (rFrom >= 0.0) ? rFrom : 0.0;
            fdTo = (rTo > 0.0) ? rTo : 1e9;
            fdDtMin = 0.4 / f; fdDtMax = 2.5 / f;
            Log("framedump gate [" + F(fdFrom) + "," + F(fdTo) + "] dt=[" + F(fdDtMin) + "," + F(fdDtMax) + "]");
        }
        double t = (double)c.songposition_minusi;
        if (t < fdFrom - 1e-6 || t > fdTo + 1e-6) { fdLastT = t; return; }
        if (!double.IsNaN(fdLastT))
        {
            double d = t - fdLastT;
            if (Math.Abs(d) < 1e-7) return;                 // 时钟没推进，不重复落
            if (d < fdDtMin || d > fdDtMax) { fdLastT = t; return; }   // 快推/回跳/卡帧：不是正常一帧，丢弃
        }
        fdLastT = t;
        string st = "-";
        try { if (scrController.instance != null) st = scrController.instance.state.ToString(); } catch { }
        if (!st.StartsWith("PlayerControl")) { return; }     // 只取可玩段（Countdown/Start/Pause 的画面不是真值）
        fdTick++;
        if (fdStride > 1 && (fdTick % fdStride) != 0) return;
        if (fdFrames == null) OpenFrameDump();
        if (sceneInv && fdRows == 0)
        {
            try
            {
                DumpAll(Path.Combine(outdir, "sceneinv_all.txt"));
                DumpFilters(Path.Combine(outdir, "sceneinv_filters.txt"), t);
                DumpCamera(Path.Combine(outdir, "sceneinv_camera.txt"), t);
                DumpDecos(Path.Combine(outdir, "sceneinv_decos.txt"), t);
                Log("sceneinv written at t=" + F(t));
            }
            catch (Exception e) { Log("sceneinv FAIL " + e.Message); }
        }
        DumpFrameSet(t);
        fdRows++;
        if ((fdRows % 300) == 0) Log("framedump rows=" + fdRows + " t=" + F(t));
    }

    static FieldInfo fiSizeTweenTime = null;
    static bool fiSizeTweenChecked = false;

    static StringBuilder fdFilterSb = new StringBuilder(4096);

    void DumpFrameSet(double t)
    {
        var ci = CultureInfo.InvariantCulture;
        DumpPacket pkt;
        if (dumpPool == null || !dumpPool.TryDequeue(out pkt)) pkt = new DumpPacket();

        scrCamera sc = null;
        try { sc = scrCamera.instance; } catch { }
        Vector3 cp = Vector3.zero; float rotz = 0f, ortho = -1f, fov = -1f;
        float zs = -1f, stt = -1f, um = -1f;
        if (sc != null)
        {
            Transform tr = sc.transform;
            cp = tr.position; rotz = tr.eulerAngles.z;
            Camera cc = null;
            try { cc = sc.GetComponent<Camera>(); } catch { }
            if (cc != null) { ortho = cc.orthographicSize; fov = cc.fieldOfView; }
            try { zs = sc.zoomSize; um = sc.userSizeMultiplier; } catch { }
            try
            {
                if (!fiSizeTweenChecked)
                {
                    fiSizeTweenChecked = true;
                    fiSizeTweenTime = typeof(scrCamera).GetField("sizeTweenTime", BindingFlags.NonPublic | BindingFlags.Instance);
                }
                if (fiSizeTweenTime != null) stt = (float)fiSizeTweenTime.GetValue(sc);
            }
            catch { }
        }
        int curFl = -1; string state = "-";
        try { if (scrController.instance != null) { curFl = scrController.instance.currentFloorID; state = scrController.instance.state.ToString(); } } catch { }
        var fl = (scrLevelMaker.instance != null) ? scrLevelMaker.instance.listFloors : null;
        if (fl != null && fl.Count > 0)
        {
            int lo = 0, hi = fl.Count - 1, byT = -1;
            while (lo <= hi)
            {
                int mid = (lo + hi) >> 1;
                if ((double)fl[mid].entryTime <= t) { byT = mid; lo = mid + 1; } else hi = mid - 1;
            }
            if (byT >= 0) curFl = byT;
        }
        float ppx = 0f, ppy = 0f, plx = 0f, ply = 0f;
        try
        {
            scrPlanet pl = (ADOBase.controller != null) ? ADOBase.controller.chosenPlanet : null;
            if (pl != null) { Vector3 p = pl.transform.position; ppx = p.x; ppy = p.y; }
        }
        catch { }
        try
        {
            if (ADOBase.playerManager != null && ADOBase.playerManager.players != null && ADOBase.playerManager.players.Length > 0)
            { Vector3 lp = ADOBase.playerManager.players[0].transform.position; plx = lp.x; ply = lp.y; }
        }
        catch { }
        float flashTimer = -1f, flashDur = -1f;
        try { flashTimer = scrFlash.colortimer; flashDur = scrFlash.colorduration; } catch { }

        pkt.row = fdRows; pkt.t = t;
        pkt.cpx = cp.x; pkt.cpy = cp.y; pkt.rotz = rotz; pkt.ortho = ortho;
        pkt.zs = zs; pkt.stt = stt; pkt.um = um; pkt.curFl = curFl; pkt.state = state;
        pkt.ppx = ppx; pkt.ppy = ppy; pkt.plx = plx; pkt.ply = ply;
        pkt.ts = Time.timeScale; pkt.capFps = Time.captureFramerate;
        pkt.flashTimer = flashTimer; pkt.flashDur = flashDur; pkt.fov = fov;

        // --- 砖（窗口） ---
        pkt.tileCount = 0;
        if (fl != null && fl.Count > 0)
        {
            if (fdTileSrs == null || fdTileSrs.Count != fl.Count)
            {
                fdTileSrs = new System.Collections.Generic.List<SpriteRenderer>(fl.Count);
                fdTileTrs = new System.Collections.Generic.List<Transform>(fl.Count);
                for (int i = 0; i < fl.Count; i++)
                {
                    // 不在开场一次性缓存：原版 scrFloor 的砖面 SpriteRenderer 是 SetSpriteFromChar
                    //   时才挂上去的，开场缓存只有前几块砖拿得到 ⇒ tile 1..5 的 sr_*/so/en 恒 -1/-9999
                    //   （6.643 的探针盲区）。改成逐帧对 null 的砖懒取（含 inactive 子物体）。
                    fdTileSrs.Add(null);
                    fdTileTrs.Add(fl[i].transform);
                }
            }
            int a = Math.Max(0, curFl - fdTileHalf), b = Math.Min(fl.Count - 1, curFl + fdTileHalf);
            int needT = (b >= a && a >= 0) ? (b - a + 1) : 0;
            if (needT > 0)
            {
                if (pkt.tiles == null || pkt.tiles.Length < needT) pkt.tiles = new TileSnap[needT + 8];
                int k = 0;
                for (int i = a; i <= b; i++)
                {
                    Transform tr = fdTileTrs[i];
                    Vector3 p = tr.position, ls = tr.lossyScale;
                    SpriteRenderer sr = fdTileSrs[i];
                    if (sr == null)
                    {
                        // 懒取（见上面缓存处的说明）：含 inactive 子物体，取到就记住
                        try { sr = fl[i].GetComponentInChildren<SpriteRenderer>(true); } catch { }
                        fdTileSrs[i] = sr;
                    }
                    TileSnap ts = new TileSnap { idx = i, x = p.x, y = p.y, rz = tr.eulerAngles.z, sx = ls.x, sy = ls.y, r = -1f, g = -1f, b = -1f, a = -1f, so = -9999, en = -1 };
                    // 颜色真源 = scrFloor.floorRenderer.color —— 那正是 ColorFloor/TweenColor（换色事件）
                    // 与 SetTrackStyle 写的那个属性（FloorRenderer.cs:18 抽象 color；scrFloor.cs:30 公开字段）。
                    // 旧实现取 GetComponentInChildren<SpriteRenderer>()，拿到的是子物体上另一张 SR（恒 1,1,1,0.8），
                    // 所以换色在 tiles.csv 里完全看不见（6.643 的探针盲区）。
                    bool gotColor = false;
                    try
                    {
                        FloorRenderer fr = fl[i].floorRenderer;
                        if (fr != null)
                        {
                            Color col = fr.color;
                            ts.r = col.r; ts.g = col.g; ts.b = col.b; ts.a = col.a;
                            ts.so = fr.sortingOrder;
                            try { ts.en = fr.renderer != null && fr.renderer.enabled ? 1 : 0; } catch { ts.en = 1; }
                            gotColor = true;
                        }
                    }
                    catch { }
                    if (!gotColor)
                    {
                        if (sr == null)
                        {
                            // 兜底：含 inactive 子物体（见上面缓存处的说明）
                            try { sr = fl[i].GetComponentInChildren<SpriteRenderer>(true); } catch { }
                            fdTileSrs[i] = sr;
                        }
                        if (sr != null)
                        {
                            Color col = sr.color;
                            ts.r = col.r; ts.g = col.g; ts.b = col.b; ts.a = col.a;
                            ts.so = sr.sortingOrder; ts.en = sr.enabled ? 1 : 0;
                        }
                    }
                    pkt.tiles[k++] = ts;
                }
                pkt.tileCount = k;
            }
        }

        // --- 装饰（全量，元数据缓存一次） ---
        pkt.decoCount = 0;
        if (fdDecoStride <= 1 || (fdRows % fdDecoStride) == 0)
        try
        {
            scrDecorationManager dm = scrDecorationManager.instance;
            if (dm != null && dm.allDecorations != null)
            {
                int dc = dm.allDecorations.Count;
                if (fdDecoCache == null || fdDecoCache.Length != dc)
                {
                    fdDecoCache = new DecoCacheEntry[dc];
                    for (int i = 0; i < dc; i++)
                    {
                        scrVisualDecoration v = dm.allDecorations[i] as scrVisualDecoration;
                        if (v == null)
                        {
                            scrObjectDecoration od = dm.allDecorations[i] as scrObjectDecoration;
                            if (od == null)
                            {
                                fdDecoCache[i] = new DecoCacheEntry { idx = i, kind = 0, prefix = ",?,?,-,", tr = null, sr = null };
                            }
                            else
                            {
                                fdDecoCache[i] = new DecoCacheEntry { idx = i, kind = 1, prefix = ",obj," + SafeTag(od.decorationTag) + "," + od.objectType.ToString() + ",", tr = od.transform, sr = null };
                            }
                        }
                        else
                        {
                            SpriteRenderer sr = v.spriteRenderer;
                            if (sr == null)
                            {
                                fdDecoCache[i] = new DecoCacheEntry { idx = i, kind = 2, prefix = ",vis," + SafeTag(v.decorationTag) + ",-,", tr = null, sr = null };
                            }
                            else
                            {
                                string sp = (sr.sprite != null) ? ((sr.sprite.texture != null) ? sr.sprite.texture.name : sr.sprite.name) : "-";
                                fdDecoCache[i] = new DecoCacheEntry { idx = i, kind = 3, prefix = ",vis," + SafeTag(v.decorationTag) + "," + sp + ",", tr = sr.transform, sr = sr };
                            }
                        }
                    }
                }
                if (dc > 0)
                {
                    if (pkt.decos == null || pkt.decos.Length < dc) pkt.decos = new DecoSnap[dc];
                    for (int i = 0; i < dc; i++)
                    {
                        DecoCacheEntry ce = fdDecoCache[i];
                        DecoSnap ds = new DecoSnap { idx = i, kind = ce.kind };
                        if (ce.kind == 1 && ce.tr != null)
                        {
                            Vector3 ow = ce.tr.position, ol = ce.tr.localScale;
                            ds.x = ow.x; ds.y = ow.y; ds.rz = ce.tr.eulerAngles.z; ds.sx = ol.x; ds.sy = ol.y;
                        }
                        else if (ce.kind == 3 && ce.sr != null)
                        {
                            Vector3 wp = ce.tr.position, ws = ce.tr.lossyScale;
                            Color col = ce.sr.color;
                            ds.x = wp.x; ds.y = wp.y; ds.rz = ce.tr.rotation.eulerAngles.z; ds.sx = ws.x; ds.sy = ws.y;
                            ds.r = col.r; ds.g = col.g; ds.b = col.b; ds.a = col.a;
                            ds.so = ce.sr.sortingOrder; ds.en = ce.sr.enabled ? 1 : 0;
                        }
                        pkt.decos[i] = ds;
                    }
                    pkt.decoCount = dc;
                }
            }
        }
        catch (Exception e) { if (fdRows < 3) Log("framedump decos FAIL " + e.Message); }

        // --- 相机上的滤镜栈（反射缓存一次） ---
        pkt.filterBlock = null;
        try
        {
            if (fdFilterCache == null)
            {
                Camera cam = PickCam();
                if (cam != null)
                {
                    fdFilterCache = new List<FilterCacheEntry>();
                    MonoBehaviour[] comps = cam.GetComponents<MonoBehaviour>();
                    for (int i = 0; i < comps.Length; i++)
                    {
                        MonoBehaviour mb = comps[i];
                        if (mb == null) continue;
                        string tn = mb.GetType().Name;
                        if (tn.IndexOf("CameraFilter", StringComparison.OrdinalIgnoreCase) < 0) continue;
                        FieldInfo[] fs = mb.GetType().GetFields(BindingFlags.Public | BindingFlags.Instance);
                        var keep = new List<FieldInfo>();
                        for (int k = 0; k < fs.Length; k++)
                        {
                            string fn = fs[k].Name.ToLowerInvariant();
                            if (fn.IndexOf("intensity") < 0 && fn.IndexOf("exposure") < 0 && fn.IndexOf("bright") < 0
                                && fn.IndexOf("gamma") < 0 && fn.IndexOf("threshold") < 0 && fn.IndexOf("fade") < 0) continue;
                            keep.Add(fs[k]);
                        }
                        fdFilterCache.Add(new FilterCacheEntry { mb = mb, name = tn, fields = keep.ToArray() });
                    }
                }
            }
            if (fdFilterCache != null && fdFilterCache.Count > 0)
            {
                fdFilterSb.Length = 0;
                string rowStr = fdRows.ToString(ci);
                for (int i = 0; i < fdFilterCache.Count; i++)
                {
                    FilterCacheEntry fc = fdFilterCache[i];
                    if (fc.mb == null) continue;
                    bool en = fc.mb.enabled;
                    fdFilterSb.Append(rowStr).Append(',').Append(fc.name).Append(',').Append(en ? '1' : '0').Append(',');
                    if (en)
                    {
                        for (int k = 0; k < fc.fields.Length; k++)
                        {
                            object val = null;
                            try { val = fc.fields[k].GetValue(fc.mb); } catch { }
                            if (val == null) continue;
                            string sv = "";
                            try { sv = Convert.ToDouble(val, ci).ToString("R", ci); } catch { sv = val.ToString(); }
                            fdFilterSb.Append(fc.fields[k].Name).Append('=').Append(sv).Append(';');
                        }
                    }
                    fdFilterSb.Append('\n');
                }
                pkt.filterBlock = fdFilterSb.ToString();
            }
        }
        catch (Exception e) { if (fdRows < 3) Log("framedump filters FAIL " + e.Message); }

        if (dumpQueue != null)
        {
            int spin = 0;
            while (dumpQueue.Count > 64 && spin++ < 200) Thread.Sleep(1);
            dumpQueue.Enqueue(pkt);
            dumpWake.Set();
        }
    }

    static string SafeTag(string s) { return string.IsNullOrEmpty(s) ? "-" : s.Replace(',', ' ').Replace('\t', ' '); }

    // 逐帧记录相机轨迹（rottrace=1）：单帧截图只能看相位，运镜对不对必须看连续轨迹
    void TraceRot()
    {
        try
        {
            scrConductor c = scrConductor.instance;
            if (c == null) return;
            double t = c.songposition_minusi;
            if (t < rotTMin || t > rotTMax) return;
            scrCamera cam = scrCamera.instance;
            if (cam == null) return;
            if (rotW == null)
            {
                rotW = new System.IO.StreamWriter(Path.Combine(outdir, "rottrace.csv"), false);
                rotW.WriteLine("# song_t,rotZ,posx,posy,ortho,zoomSize,camsizenormal,pulsemagnitude,fromsize,tosize,userMul,pulseT,sizeTweenTime,floor,tilex,tiley,planetx,planety,playerx,playery");
                rotW.Flush();
            }
            Transform tr = cam.transform;
            float ortho = -1f;
            try { Camera cc = cam.GetComponent<Camera>(); if (cc != null) ortho = cc.orthographicSize; } catch { }
            float zs = -1f, csn = -1f, pm = -1f, fs = -1f, ts = -1f, um = -1f, pt = -1f, stt = -1f;
            try
            {
                zs = cam.zoomSize; csn = cam.camsizenormal; pm = cam.pulsemagnitude;
                fs = cam.fromsize; ts = cam.tosize; um = cam.userSizeMultiplier;
                System.Reflection.FieldInfo fpt = typeof(scrCamera).GetField("pulsetimer", System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance);
                if (fpt != null) pt = (float)fpt.GetValue(cam);
                System.Reflection.FieldInfo fst = typeof(scrCamera).GetField("sizeTweenTime", System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance);
                if (fst != null) stt = (float)fst.GetValue(cam);
            }
            catch { }
            int curFl = -1;
            try { if (scrController.instance != null) curFl = scrController.instance.currentFloorID; } catch { }
            // 6.238：编辑器 Play 里 currentFloorID 恒为 0，改用 entryTime 扫一遍求当前砖（与 DumpTileWin 同法）
            int cfByT = -1;
            try
            {
                scrLevelMaker lmF = scrLevelMaker.instance;
                if (lmF != null && lmF.listFloors != null)
                {
                    var lf = lmF.listFloors;
                    for (int i = 0; i < lf.Count; i++) { if ((double)lf[i].entryTime <= t) cfByT = i; else break; }
                }
            }
            catch { }
            // 6.238：跟随相机真值 —— 同时记「当前砖世界坐标」和「行星（玩家）世界坐标」，
            //   用来反解 scrCamera 的 follow lerp（pos = Lerp(frompos, topos+offset, timer/camspeed)）
            //   到底给相机留下了多少滞后，以及我方「锚点钉死」的写法差多少。
            float tpx = 0f, tpy = 0f, ppx = 0f, ppy = 0f, plx = 0f, ply = 0f;
            try
            {
                scrLevelMaker lm2 = scrLevelMaker.instance;
                int cfu = (cfByT >= 0) ? cfByT : curFl;
                if (lm2 != null && lm2.listFloors != null && cfu >= 0 && cfu < lm2.listFloors.Count)
                {
                    Vector3 fp = lm2.listFloors[cfu].transform.position;
                    tpx = fp.x; tpy = fp.y;
                }
            }
            catch { }
            try
            {
                scrPlanet pl2 = ADOBase.controller != null ? ADOBase.controller.chosenPlanet : null;
                if (pl2 != null) { Vector3 pp = pl2.transform.position; ppx = pp.x; ppy = pp.y; }
            }
            catch { }
            try
            {
                if (ADOBase.playerManager != null && ADOBase.playerManager.players != null && ADOBase.playerManager.players.Length > 0)
                { Vector3 lp = ADOBase.playerManager.players[0].transform.position; plx = lp.x; ply = lp.y; }
            }
            catch { }
            rotW.WriteLine(F(t) + "," + F(tr.eulerAngles.z) + "," + F(tr.position.x) + "," + F(tr.position.y) + "," + F(ortho) + "," + F(zs)
                + "," + F(csn) + "," + F(pm) + "," + F(fs) + "," + F(ts) + "," + F(um) + "," + F(pt) + "," + F(stt) + "," + ((cfByT >= 0) ? cfByT : curFl)
                + "," + F(tpx) + "," + F(tpy) + "," + F(ppx) + "," + F(ppy) + "," + F(plx) + "," + F(ply));
            rotW.Flush();
            if (tileDump) DumpTileWin(t);
        }
        catch { }
    }

    // 砖窗口真值（tiledump=1）：把当前 song_t 对应楼层的 ±40 砖世界坐标、玩家与相机世界坐标落盘，
    // 用来判断「我方砖世界布局 vs 原版」是常数平移还是尺度/布局不同（= 相机运镜问题还是摆砖问题）。
    void DumpTileWin(double t)
    {
        try
        {
            scrLevelMaker lm = scrLevelMaker.instance;
            if (lm == null || lm.listFloors == null || lm.listFloors.Count == 0) return;
            var fl = lm.listFloors;
            int n = fl.Count;
            int cf = -1;
            for (int i = 0; i < n; i++) { if ((double)fl[i].entryTime <= t) cf = i; else break; }
            if (cf < 0) cf = 0;
            StringBuilder sb = new StringBuilder();
            sb.Append("# song_t=").Append(F(t)).Append(" curFloor=").Append(cf).Append(" n=").Append(n)
              .Append(" tileSize=").Append(F(ADOBase.controller.tileSize)).Append('\n');
            Vector3 cp = Vector3.zero;
            try { if (scrCamera.instance != null) cp = scrCamera.instance.transform.position; } catch { }
            sb.Append("# cam=").Append(F(cp.x)).Append(',').Append(F(cp.y)).Append('\n');
            int a = Math.Max(0, cf - 40), b = Math.Min(n - 1, cf + 40);
            for (int i = a; i <= b; i++)
            {
                Vector3 p = fl[i].transform.position;
                sb.Append(i).Append('\t').Append(F(p.x)).Append('\t').Append(F(p.y)).Append('\n');
            }
            File.WriteAllText(Path.Combine(outdir, "tilewin.csv"), sb.ToString());
            DumpTileArt(fl, cf);
        }
        catch (Exception e) { Log("tiledump fail " + e.Message); }
    }

    // 砖体画法真值（tiledump=1 附带）：把当前砖用的 sprite 区域、材质、颜色、各子 SpriteRenderer 的
    // 名字/颜色/缩放全部落盘，并把 sprite 的 atlas 区域裁成 png（tile_art_<i>.png），
    // 这样「砖体是暗的 + 只有一条亮边」到底是美术贴图自带、还是 topGlow/bottomGlow 叠加，一眼可判。
    void DumpTileArt(System.Collections.Generic.List<scrFloor> fl, int cf)
    {
        try
        {
            StringBuilder sb = new StringBuilder();
            sb.Append("# song_t art dump floor=").Append(cf).Append('\n');
            for (int k = 0; k < 3; k++)
            {
                int i = cf + k;
                if (i < 0 || i >= fl.Count) continue;
                scrFloor fs = fl[i];
                Sprite sp = null; Color col = Color.clear; Vector3 ls = Vector3.one;
                try { if (fs.floorRenderer != null) { sp = fs.floorRenderer.sprite; col = fs.floorRenderer.color; ls = fs.floorRenderer.transform.localScale; } } catch { }
                sb.Append("F").Append(i)
                  .Append("\tsprite=").Append(sp != null ? sp.name : "-")
                  .Append("\trect=").Append(sp != null ? F(sp.rect.x) + "," + F(sp.rect.y) + "," + F(sp.rect.width) + "," + F(sp.rect.height) : "-")
                  .Append("\tppu=").Append(sp != null ? F(sp.pixelsPerUnit) : "-")
                  .Append("\ttex=").Append(sp != null && sp.texture != null ? sp.texture.name + "(" + sp.texture.width + "x" + sp.texture.height + ")" : "-")
                  .Append("\tcolor=").Append(F(col.r) + "," + F(col.g) + "," + F(col.b) + "," + F(col.a))
                  .Append("\tlocalScale=").Append(F(ls.x) + "," + F(ls.y))
                  .Append("\tmarginScale=").Append(F(fs.marginScale))
                  .Append("\tradiusScale=").Append(F(fs.radiusScale))
                  .Append('\n');
                try
                {
                    var mr = fs.floorRenderer.renderer;
                    if (mr != null && mr.sharedMaterial != null)
                    {
                        Material m = mr.sharedMaterial;
                        sb.Append("    mat=").Append(m.shader != null ? m.shader.name : "-")
                          .Append(" mainTex=").Append(m.HasProperty("_MainTex") && m.GetTexture("_MainTex") != null ? m.GetTexture("_MainTex").name : "-")
                          .Append(" sortingLayer=").Append(mr.sortingLayerName).Append(" order=").Append(mr.sortingOrder).Append('\n');
                    }
                }
                catch { }
                AppendSR(sb, "    topGlow", fs.topGlow);
                AppendSR(sb, "    bottomGlow", fs.bottomGlow);
                AppendSR(sb, "    iconsprite", fs.iconsprite);
                AppendSR(sb, "    outline", fs.outlineSprite);
                // 材质参数真值（ADOFAI/FloorMesh 的 CB 全量）：砖体暗/亮边的比例全靠这几个数
                try
                {
                    var mr2 = fs.floorRenderer.renderer;
                    Material m2 = (mr2 != null) ? mr2.sharedMaterial : null;
                    if (m2 != null)
                    {
                        string[] floats = { "_Active","_IconFlipped","_AbsoluteInset","_Sprite","_TileScale","_PerlinScale",
                                            "_PerlinStrength","_ShadowTune","_IconAngle","_IconScale","_Flash","_FlashColor",
                                            "_TextureRatio","_Alpha","_Inset","PixelSnap" };
                        sb.Append("    P");
                        foreach (string pn2 in floats)
                            if (m2.HasProperty(pn2)) sb.Append("\t").Append(pn2).Append("=").Append(F(m2.GetFloat(pn2)));
                        string[] vecs = { "_Tint","_Color","_CommentColor","_IconColor","_ShadowColor" };
                        foreach (string pn2 in vecs)
                            if (m2.HasProperty(pn2)) { Vector4 v4 = m2.GetVector(pn2); sb.Append("\t").Append(pn2).Append("=").Append(F(v4.x) + "," + F(v4.y) + "," + F(v4.z) + "," + F(v4.w)); }
                        if (m2.HasProperty("_UV2Offset")) { Vector4 v4 = m2.GetVector("_UV2Offset"); sb.Append("\t_UV2Offset=").Append(F(v4.x) + "," + F(v4.y) + "," + F(v4.z) + "," + F(v4.w)); }
                        sb.Append('\n');
                        try
                        {
                            Bounds lb = mr2 != null ? mr2.localBounds : default(Bounds);
                            MeshFilter mf = fs.GetComponent<MeshFilter>();
                            int vc = (mf != null && mf.sharedMesh != null) ? mf.sharedMesh.vertexCount : -1;
                            Bounds mb = (mf != null && mf.sharedMesh != null) ? mf.sharedMesh.bounds : default(Bounds);
                            Vector3 scl = fs.floorRenderer.transform.lossyScale;
                            sb.Append("    BOUNDS local=").Append(F(lb.size.x) + "x" + F(lb.size.y))
                              .Append(" center=").Append(F(lb.center.x) + "," + F(lb.center.y))
                              .Append(" mesh=").Append(F(mb.size.x) + "x" + F(mb.size.y)).Append(" vtx=").Append(vc)
                              .Append(" lossyScale=").Append(F(scl.x) + "," + F(scl.y))
                              .Append(" worldSize=").Append(F(lb.size.x * scl.x) + "x" + F(lb.size.y * scl.y)).Append('\n');
                            sb.Append("    floorPos=").Append(F(fs.transform.position.x) + "," + F(fs.transform.position.y))
                              .Append(" rotZ=").Append(F(fs.transform.eulerAngles.z)).Append('\n');
                            // 6.232：bounds 1.560x1.120 与「原版亮带间距 13px」自相矛盾，
                            //   直接把 mesh 顶点 + UV 打出来看真实四边形（16 顶点 = 可能含 shadow 裙边）。
                            if (mf != null && mf.sharedMesh != null && vc > 0 && vc <= 64)
                            {
                                try
                                {
                                    Vector3[] vs = mf.sharedMesh.vertices;
                                    Vector2[] uvs = mf.sharedMesh.uv;
                                    Vector2[] uv2 = mf.sharedMesh.uv2;
                                    sb.Append("    MESHVERTS n=").Append(vc).Append(" mbc=").Append(F(mf.sharedMesh.bounds.center.x) + "," + F(mf.sharedMesh.bounds.center.y)).Append('\n');
                                    for (int vi = 0; vi < vc; vi++)
                                    {
                                        sb.Append("      v").Append(vi).Append('=').Append(F(vs[vi].x) + "," + F(vs[vi].y) + "," + F(vs[vi].z));
                                        if (uvs != null && vi < uvs.Length) sb.Append(" uv=").Append(F(uvs[vi].x) + "," + F(uvs[vi].y));
                                        if (uv2 != null && vi < uv2.Length) sb.Append(" uv2=").Append(F(uv2[vi].x) + "," + F(uv2[vi].y));
                                        sb.Append('\n');
                                    }
                                    int[] tri = mf.sharedMesh.triangles;
                                    sb.Append("    MESHTRI n=").Append(tri.Length).Append(" first=");
                                    for (int ti = 0; ti < tri.Length && ti < 30; ti++) sb.Append(tri[ti]).Append(',');
                                    sb.Append('\n');
                                }
                                catch (Exception e4) { sb.Append("    MESHVERTS fail ").Append(e4.Message).Append('\n'); }
                            }
                        }
                        catch (Exception e3) { sb.Append("    BOUNDS fail ").Append(e3.Message).Append('\n'); }
                        if (k == 0)
                        {
                            string[] texs = { "_MainTex", "_TileTex", "_PerlinTex", "_IconTex", "_IconOutlineTex" };
                            foreach (string tn2 in texs)
                            {
                                if (!m2.HasProperty(tn2)) continue;
                                Texture tx2 = m2.GetTexture(tn2);
                                if (tx2 == null) continue;
                                sb.Append("    TEX ").Append(tn2).Append('=').Append(tx2.name).Append(' ').Append(tx2.width).Append('x').Append(tx2.height).Append('\n');
                                SaveTexRegion(tx2, new Rect(0, 0, tx2.width, tx2.height), Path.Combine(outdir, "tex" + tn2 + ".png"));
                            }
                        }
                    }
                }
                catch (Exception e2) { sb.Append("    P fail ").Append(e2.Message).Append('\n'); }
                if (sp != null && sp.texture != null && k == 0) SaveTexRegion(sp.texture, sp.rect, Path.Combine(outdir, "tile_art_" + i + ".png"));
            }
            File.WriteAllText(Path.Combine(outdir, "tileart.txt"), sb.ToString());
        }
        catch (Exception e) { Log("tileart fail " + e.Message); }
    }

    void AppendSR(StringBuilder sb, string label, SpriteRenderer sr)
    {
        try
        {
            if (sr == null) { sb.Append(label).Append("=null\n"); return; }
            Sprite s = sr.sprite;
            Color c = sr.color;
            Vector3 ls = sr.transform.lossyScale;
            sb.Append(label).Append(" sprite=").Append(s != null ? s.name : "-")
              .Append(" tex=").Append(s != null && s.texture != null ? s.texture.name : "-")
              .Append(" color=").Append(F(c.r) + "," + F(c.g) + "," + F(c.b) + "," + F(c.a))
              .Append(" scale=").Append(F(ls.x) + "," + F(ls.y))
              .Append(" en=").Append(sr.enabled ? "1" : "0")
              .Append(" order=").Append(sr.sortingOrder).Append('\n');
        }
        catch (Exception e) { sb.Append(label).Append(" err ").Append(e.Message).Append('\n'); }
    }

    // 把 atlas 的某块区域拷成可读 png（资产贴图通常 isReadable=false，必须走 RenderTexture）
    void SaveTexRegion(Texture src, Rect area, string path)
    {
        int w = Math.Max(1, (int)area.width), h = Math.Max(1, (int)area.height);
        RenderTexture rt = RenderTexture.GetTemporary(w, h, 0, RenderTextureFormat.ARGB32, RenderTextureReadWrite.sRGB);
        RenderTexture prev = RenderTexture.active;
        try
        {
            Graphics.Blit(src, rt, new Vector2(area.width / src.width, area.height / src.height),
                                        new Vector2(area.x / src.width, area.y / src.height));
            RenderTexture.active = rt;
            Texture2D t2 = new Texture2D(w, h, TextureFormat.RGBA32, false);
            t2.ReadPixels(new Rect(0, 0, w, h), 0, 0);
            t2.Apply();
            File.WriteAllBytes(path, t2.EncodeToPNG());
            UnityEngine.Object.Destroy(t2);
            Log("tile art saved " + path + " " + w + "x" + h);
        }
        catch (Exception e) { Log("SaveTexRegion fail " + e.Message); }
        finally { RenderTexture.active = prev; RenderTexture.ReleaseTemporary(rt); }
    }

    void DumpCamRT(string path)
    {
        StringBuilder sb = new StringBuilder();
        MeshRenderer[] mrs = Resources.FindObjectsOfTypeAll<MeshRenderer>();
        RenderTexture rt = null; MeshRenderer quad = null;
        sb.Append("# camrt screen=").Append(Screen.width).Append('x').Append(Screen.height).Append('\n');
        sb.Append("## all MeshRenderer with RenderTexture mainTexture\n");
        for (int i = 0; i < mrs.Length; i++)
        {
            MeshRenderer mr0 = mrs[i];
            if (mr0 == null) continue;
            Material sm = mr0.sharedMaterial;
            if (sm == null) continue;
            RenderTexture r0 = sm.mainTexture as RenderTexture;
            if (r0 == null) continue;
            sb.Append("MR ").Append(mr0.gameObject.name).Append(" parent=").Append(mr0.transform.parent != null ? mr0.transform.parent.name : "-")
              .Append(" shader=").Append(sm.shader != null ? sm.shader.name : "-")
              .Append(" color=").Append(Str4(sm.color))
              .Append(" rt=").Append(r0.width).Append('x').Append(r0.height).Append(' ').Append(r0.format)
              .Append(" active=").Append(mr0.gameObject.activeInHierarchy).Append(" enabled=").Append(mr0.enabled)
              .Append(" layer=").Append(mr0.gameObject.layer)
              .Append(" rq=").Append(sm.renderQueue).Append('\n');
            if (sm.HasProperty("_Color")) sb.Append("   _Color=").Append(Str4(sm.GetColor("_Color"))).Append('\n');
            if (sm.HasProperty("_Alpha")) sb.Append("   _Alpha=").Append(sm.GetFloat("_Alpha").ToString("F3", CultureInfo.InvariantCulture)).Append('\n');
            if (rt == null && r0.width == Screen.width) { rt = r0; quad = mr0; }
        }
        sb.Append("## picked\n");
        sb.Append("# camrt screen=").Append(Screen.width).Append('x').Append(Screen.height).Append('\n');
        if (quad == null) { sb.Append("no quad with RT mainTexture\n"); File.WriteAllText(path, sb.ToString()); return; }
        Material qm = quad.sharedMaterial;
        sb.Append("QUAD go=").Append(quad.gameObject.name).Append(" parent=").Append(quad.transform.parent != null ? quad.transform.parent.name : "-")
          .Append(" shader=").Append(qm.shader != null ? qm.shader.name : "-")
          .Append(" color=").Append(Str4(qm.color)).Append(" renderQueue=").Append(qm.renderQueue).Append('\n');
        string[] f4 = { "_Color", "_TintColor", "_RendererColor", "_Alpha", "_Intensity", "_Brightness", "_Multiplier" };
        for (int i = 0; i < f4.Length; i++) { if (qm.HasProperty(f4[i])) { sb.Append("  prop ").Append(f4[i]).Append('=').Append(Str4(qm.GetColor(f4[i]))).Append('\n'); } }
        sb.Append("RT fmt=").Append(rt.format).Append(" size=").Append(rt.width).Append('x').Append(rt.height)
          .Append(" sRGB=").Append(rt.sRGB).Append(" depth=").Append(rt.depth).Append(" msaa=").Append(rt.antiAliasing).Append('\n');
        RenderTexture prev = RenderTexture.active;
        try
        {
            RenderTexture.active = rt;
            Texture2D tx = new Texture2D(rt.width, rt.height, TextureFormat.RGBA32, false);
            tx.ReadPixels(new Rect(0f, 0f, (float)rt.width, (float)rt.height), 0, 0);
            tx.Apply();
            Color32[] px = tx.GetPixels32();
            int w = rt.width, h = rt.height;
            // 找最亮像素 + 统计
            int bi = 0; int bv = -1;
            for (int i = 0; i < px.Length; i++) { int s = px[i].r + px[i].g + px[i].b; if (s > bv) { bv = s; bi = i; } }
            int bx = bi % w, by = bi / w;
            sb.Append("RT brightest at ").Append(bx).Append(',').Append(by).Append(" rgba=")
              .Append(px[bi].r).Append(',').Append(px[bi].g).Append(',').Append(px[bi].b).Append(',').Append(px[bi].a).Append('\n');
            // 采样 refwhite 位置（世界 cp-2.6,-3.2）与门位置
            int[,] pts = new int[,] { { 652, 1080 - 859 }, { 1131, 1080 - 525 }, { 900, 1080 - 540 } };
            for (int i = 0; i < 3; i++)
            {
                int x = pts[i, 0], y = pts[i, 1];
                if (x < 0 || y < 0 || x >= w || y >= h) continue;
                Color32 c = px[y * w + x];
                sb.Append("  rt@").Append(x).Append(',').Append(y).Append(" rgba=").Append(c.r).Append(',').Append(c.g).Append(',').Append(c.b).Append(',').Append(c.a).Append('\n');
            }
            // alpha 直方图
            int[] hist = new int[8]; for (int i = 0; i < px.Length; i++) hist[px[i].a / 32]++; 
            sb.Append("  alphaHist(32-bucket)="); for (int i = 0; i < 8; i++) sb.Append(hist[i]).Append(i < 7 ? "," : "\n");
            UnityEngine.Object.Destroy(tx);
        }
        catch (Exception e) { sb.Append("read RT failed: ").Append(e.Message).Append('\n'); }
        finally { RenderTexture.active = prev; }
        File.WriteAllText(path, sb.ToString());
    }

    string Str4(Color c) { return c.r.ToString("F3", CultureInfo.InvariantCulture) + "/" + c.g.ToString("F3", CultureInfo.InvariantCulture) + "/" + c.b.ToString("F3", CultureInfo.InvariantCulture) + "/" + c.a.ToString("F3", CultureInfo.InvariantCulture); }

    void MakeRefWhite()
    {
        Camera cam = null;
        Camera[] cs = Camera.allCameras;
        for (int i = 0; i < cs.Length; i++) { if (cs[i] != null && cs[i].name == "Camera") { cam = cs[i]; break; } }
        if (cam == null) cam = Camera.main;
        if (cam == null) return;
        Texture2D t = new Texture2D(8, 8, TextureFormat.RGBA32, false);
        Color32[] px = new Color32[64];
        for (int i = 0; i < 64; i++) px[i] = new Color32(255, 255, 255, 255);
        t.SetPixels32(px); t.Apply();
        t.filterMode = FilterMode.Point;
        Sprite sp = Sprite.Create(t, new Rect(0f, 0f, 8f, 8f), new Vector2(0.5f, 0.5f), 8f);
        refWhiteGo = new GameObject("RefWhite");
        SpriteRenderer a = refWhiteGo.AddComponent<SpriteRenderer>();
        a.sprite = sp; a.color = new Color(1f, 1f, 1f, 1f); a.sortingOrder = 32000;
        refWhiteGo.transform.localScale = new Vector3(0.5f, 0.5f, 1f);
        GameObject g2 = new GameObject("RefGray");
        SpriteRenderer b = g2.AddComponent<SpriteRenderer>();
        b.sprite = sp; b.color = new Color(0.5f, 0.5f, 0.5f, 1f); b.sortingOrder = 32000;
        g2.transform.SetParent(refWhiteGo.transform, false);
        g2.transform.localPosition = new Vector3(0.7f, 0f, 0f);
        g2.transform.localScale = new Vector3(0.6f, 0.6f, 1f);
        Log("refwhite created cam=" + cam.name + " ortho=" + F(cam.orthographicSize));
    }

    // dumpfx=1（台账 6.544）：一次性把每砖 plusEffects 的 MoveTrack 真值 dump 出来。
    // 判点：原版这批 positionOffset [-4,-4] 到底有没有落地（positionUsed），以及 start/end 指向哪块砖。
    void DumpPlusFx()
    {
        scrLevelMaker lm = scrLevelMaker.instance;
        if (lm == null || lm.listFloors == null || lm.listFloors.Count < 2) return;
        var fl = lm.listFloors;
        int n = fl.Count;
        if (n < 100) return;                    // 摆砖还没走完，等下一帧
        if (fl[n - 1] == null) return;
        if (!(fl[n - 1].entryTime > 0.0)) return;  // 末砖还没算拍长，说明仍在加载
        // 事件是摆砖之后另一趟才贴上去的：先探一遍，没有就下一帧再来（最多 900 帧）
        int probe = 0;
        for (int i = 0; i < n; i++)
        {
            scrFloor f0 = fl[i];
            if (f0 == null) continue;
            if (f0.plusEffects != null && f0.plusEffects.Count > 0) { probe = f0.plusEffects.Count; break; }
            var c0 = f0.GetComponents<ffxPlusBase>();
            if (c0 != null && c0.Length > 0) { probe = c0.Length; break; }
        }
        if (probe == 0)
        {
            dumpFxAttempts++;
            if (dumpFxAttempts < 900) return;
        }
        dumpFxDone = true;
        var ci = CultureInfo.InvariantCulture;
        StringBuilder sb = new StringBuilder();
        sb.Append("# floors=").Append(n).Append(" tileSize=").Append(ADOBase.controller.tileSize.ToString(ci)).Append('\n');
        sb.Append("# floor,type,floorID,start,end,posUsed,rotUsed,scaleUsed,opUsed,dur,startTime,degOff,gap,srcFloor,tgtX,tgtY,tgtRot,srcDisabled\n");
        int cnt = 0;
        for (int i = 0; i < n; i++)
        {
            scrFloor f = fl[i];
            if (f == null) continue;
            var comps = f.GetComponents<ffxPlusBase>();
            if (comps == null || comps.Length == 0)
            {
                // 兜底：plusEffects 列表里的对象（组件可能挂在子物体上）
                if (f.plusEffects == null || f.plusEffects.Count == 0) continue;
                comps = f.plusEffects.ToArray();
            }
            foreach (var comp in comps)
            {
                if (comp == null) continue;
                cnt++;
                ffxMoveFloorPlus m = comp as ffxMoveFloorPlus;
                object src = FxField(comp, "sourceLevelEvent");
                string srcFloor = (src != null) ? FxStr(FxField(src, "floor")) : "";
                string srcDis = (src != null) ? FxDisabled(src) : "";
                sb.Append(i.ToString(ci)).Append(',').Append(comp.GetType().Name).Append(',')
                  .Append(FxStr(FxField(comp, "floorID"))).Append(',');
                if (m != null)
                {
                    sb.Append(m.start.ToString(ci)).Append(',').Append(m.end.ToString(ci)).Append(',')
                      .Append(m.positionUsed ? "1" : "0").Append(',').Append(m.rotationUsed ? "1" : "0").Append(',')
                      .Append(m.scaleUsed ? "1" : "0").Append(',').Append(m.opacityUsed ? "1" : "0").Append(',')
                      .Append(m.duration.ToString("F4", ci)).Append(',').Append(comp.startTime.ToString("F4", ci)).Append(',')
                      .Append(comp.degreeOffset.ToString("F2", ci)).Append(',').Append(m.gapLength.ToString(ci)).Append(',')
                      .Append(srcFloor).Append(',')
                      .Append(m.targetPos.x.ToString("F3", ci)).Append(',').Append(m.targetPos.y.ToString("F3", ci)).Append(',')
                      .Append(m.targetRot.ToString("F2", ci)).Append(',');
                }
                else
                {
                    sb.Append(",,,,,,,,,,,").Append(srcFloor).Append(",,,,");
                }
                sb.Append(srcDis).Append('\n');
            }
        }
        sb.Append("# components=").Append(cnt).Append('\n');
        File.WriteAllText(Path.Combine(outdir, "plusfx.csv"), sb.ToString());
        Log("dumpfx written comps=" + cnt + " floors=" + n);

        // 6.546：同时落每砖的 startPos 与当前 transform.position，用来确认
        // ffxMoveFloorPlus 的 target = startPos + targetPos 里 startPos 到底是什么量。
        StringBuilder sp = new StringBuilder();
        sp.Append("# floors=").Append(n).Append('\n');
        sp.Append("# floor,startPos,curX,curY,curZ\n");
        for (int i = 0; i < n; i++)
        {
            scrFloor f = fl[i];
            if (f == null) { sp.Append(i.ToString(ci)).Append(",,,,\n"); continue; }
            object sv = FxField(f, "startPos");
            string sptxt = (sv == null) ? "" : sv.ToString();
            Vector3 cp = f.transform.position;
            sp.Append(i.ToString(ci)).Append(",\"").Append(sptxt).Append("\",")
              .Append(cp.x.ToString("F3", ci)).Append(',').Append(cp.y.ToString("F3", ci)).Append(',')
              .Append(cp.z.ToString("F3", ci)).Append('\n');
        }
        File.WriteAllText(Path.Combine(outdir, "startpos.csv"), sp.ToString());
        Log("dumpfx startpos written");
    }

    static object FxField(object o, string name)
    {
        if (o == null) return null;
        try
        {
            var t = o.GetType();
            var fi = t.GetField(name, System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance);
            if (fi != null) return fi.GetValue(o);
            var pi = t.GetProperty(name, System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance);
            if (pi != null) return pi.GetValue(o);
        }
        catch { }
        return null;
    }

    static string FxStr(object v) { return (v == null) ? "" : v.ToString(); }

    static string FxDisabled(object src)
    {
        var dict = FxField(src, "disabled") as System.Collections.IDictionary;
        if (dict == null) return "";
        StringBuilder sb = new StringBuilder();
        foreach (System.Collections.DictionaryEntry e in dict)
        {
            if (sb.Length > 0) sb.Append(';');
            sb.Append(e.Key).Append('=').Append(e.Value);
        }
        return sb.ToString();
    }

    void Update()
    {
        ApplySetProps();
        ApplySetTex();
        if (refWhite > 0f)
        {
            if (refWhiteGo == null) { try { MakeRefWhite(); } catch (Exception e) { Log("refwhite FAILED " + e.Message); } }
            if (refWhiteGo != null)
            {
                Camera cw = null; Camera[] cs2 = Camera.allCameras;
                for (int q = 0; q < cs2.Length; q++) { if (cs2[q] != null && cs2[q].name == "Camera") { cw = cs2[q]; break; } }
                if (cw != null) { Vector3 cp = cw.transform.position; refWhiteGo.transform.position = new Vector3(cp.x - 2.6f, cp.y - 3.2f, 0f); }
            }
        }
        frameN++;
        if (frameDump) { try { FrameDumpTick(); } catch (Exception e) { if (fdRows < 3) Log("framedump FAIL " + e.Message); } }
        if (dumpFx && !dumpFxDone) { try { DumpPlusFx(); } catch (Exception e) { Log("dumpfx FAIL " + e.Message); } }
        if (rotTrace) TraceRot();
        if (dumpPortalTime > 0f && !portalLiveDumped) { try { DumpPortalLive(); } catch (Exception e) { Log("DumpPortalLive FAILED: " + e); } }
        if (nohud && !hudApplied) ApplyHud();
        if (frameN % 30 == 0) { try { HideUmm(); } catch { } }

        string scene = SceneManager.GetActiveScene().name;

        if (autoRun)
        {
            float now = Time.realtimeSinceStartup;

            if (phase == 0)
            {
                if (now - bootTime < 3.0f) return;
                phaseTime = now;
                try
                {
                    scrLoader loader = scrLoader.instance;
                    if (loader == null)
                    {
                        SceneManager.LoadScene("scnEditor");
                        Log("phase0: no loader, SceneManager.LoadScene(scnEditor)");
                    }
                    else
                    {
                        GCS.sceneToLoad = "scnEditor";
                        loader.LoadSceneWithTransition(WipeDirection.StartsFromRight);
                        Log("phase0: loader.LoadSceneWithTransition -> scnEditor (from scene " + scene + ")");
                    }
                    phase = 1;
                }
                catch (Exception e) { Log("phase0 FAILED: " + e); }
                return;
            }

            if (phase == 1)
            {
                if (now - phaseTime < 1.0f) return;
                scnEditor ed = scnEditor.instance;
                if (ed == null)
                {
                    // 过渡有时不生效（仍停在 scnLevelSelect）：每 2.5 s 重试一次，最多 8 次
                    if (now - phaseTime > 2.5f)
                    {
                        retries++;
                        if (retries <= 8)
                        {
                            try
                            {
                                GCS.sceneToLoad = "scnEditor";
                                scrLoader l2 = scrLoader.instance;
                                if (l2 != null) l2.LoadSceneWithTransition(WipeDirection.StartsFromRight);
                                else SceneManager.LoadScene("scnEditor");
                                Log("phase1 retry#" + retries + " -> scnEditor (scene=" + scene + ")");
                            }
                            catch (Exception e) { Log("phase1 retry FAILED: " + e.Message); }
                        }
                        else if (retries == 9) Log("phase1 GIVE UP: still scene=" + scene);
                        phaseTime = now;
                    }
                    return;
                }
                Log("phase1: scnEditor ready (scene=" + scene + "), OpenLevel(" + chart + ")");
                try { ed.OpenLevel(chart); phase = 2; phaseTime = now; }
                catch (Exception e) { Log("phase1 OpenLevel FAILED: " + e.Message); }
                return;
            }

            if (phase == 2)
            {
                if (now - phaseTime < 1.0f) return;
                scnEditor ed = scnEditor.instance;
                if (ed == null) return;
                if (now - phaseTime > 180f) { Log("phase2 TIMEOUT waiting level load; floors=" + (ed.floors == null ? -1 : ed.floors.Count)); return; }
                scnGame cl = ed.customLevel;
                if (cl == null) return;
                int nf = ed.floors == null ? 0 : ed.floors.Count;
                if (cl.isLoading && now - phaseTime < 3.0f)
                {
                    if (frameN % 120 == 0) Log("phase2 wait: isLoading=" + cl.isLoading + " floors=" + nf + " scene=" + scene);
                    return;
                }
                Log("phase2: level loaded, floors=" + nf + "  levelPath=" + cl.levelPath);
                if (dumpTimes)
                {
                    try
                    {
                        StringBuilder sb = new StringBuilder();
                        sb.Append("#i\tentryTime\tbpm\n");
                        for (int i = 0; i < nf; i++)
                        {
                            float et = (float)ed.floors[i].entryTime;
                            float bpm = ed.floors[i].speed;
                            sb.Append(i).Append('\t').Append(et.ToString("F6", CultureInfo.InvariantCulture))
                              .Append('\t').Append(bpm.ToString("F3", CultureInfo.InvariantCulture)).Append('\n');
                        }
                        string tp = Path.Combine(outdir, "floors.txt");
                        File.WriteAllText(tp, sb.ToString(), new UTF8Encoding(false));
                        Log("dumped floor times -> " + tp + "  n=" + nf);
                    }
                    catch (Exception e) { Log("dumptimes FAILED: " + e); }
                }

                if (dumpPortal)
                {                    try
                    {
                        StringBuilder psb = new StringBuilder();
                        scrFloor last = ed.floors[nf - 1];
                        psb.Append("# last floor idx=").Append(nf - 1)
                           .Append(" isportal=").Append(last.isportal)
                           .Append(" levelnumber=").Append(last.levelnumber)
                           .Append(" pos=").Append(last.transform.position.x.ToString("F3", CultureInfo.InvariantCulture))
                           .Append(",").Append(last.transform.position.y.ToString("F3", CultureInfo.InvariantCulture))
                           .Append(" z=").Append(last.transform.position.z.ToString("F3", CultureInfo.InvariantCulture))
                           .Append('\n');
                        psb.Append("tileSize=").Append((ADOBase.controller != null ? ADOBase.controller.tileSize : -1f).ToString("F4", CultureInfo.InvariantCulture)).Append('\n');
                        SpriteRenderer[] srs = last.GetComponentsInChildren<SpriteRenderer>(true);
                        psb.Append("SpriteRenderers=").Append(srs.Length).Append('\n');
                        for (int i = 0; i < srs.Length; i++)
                        {
                            SpriteRenderer sr = srs[i];
                            Bounds b = sr.bounds;
                            psb.Append("SR[").Append(i).Append("] go=").Append(sr.gameObject.name)
                               .Append(" sprite=").Append(sr.sprite == null ? "<null>" : sr.sprite.name)
                               .Append(" spriteRect=").Append(sr.sprite == null ? "-" : (sr.sprite.rect.width.ToString("F1", CultureInfo.InvariantCulture) + "x" + sr.sprite.rect.height.ToString("F1", CultureInfo.InvariantCulture)))
                               .Append(" ppu=").Append(sr.sprite == null ? "-" : sr.sprite.pixelsPerUnit.ToString("F2", CultureInfo.InvariantCulture))
                               .Append(" color=").Append(sr.color.r.ToString("F3", CultureInfo.InvariantCulture)).Append(",")
                               .Append(sr.color.g.ToString("F3", CultureInfo.InvariantCulture)).Append(",")
                               .Append(sr.color.b.ToString("F3", CultureInfo.InvariantCulture)).Append(",")
                               .Append(sr.color.a.ToString("F3", CultureInfo.InvariantCulture))
                               .Append(" order=").Append(sr.sortingOrder)
                               .Append(" layer=").Append(sr.sortingLayerName)
                               .Append(" mat=").Append(sr.sharedMaterial == null ? "<null>" : sr.sharedMaterial.name)
                               .Append(" shader=").Append(sr.sharedMaterial == null || sr.sharedMaterial.shader == null ? "<null>" : sr.sharedMaterial.shader.name)
                               .Append(" rq=").Append(sr.sharedMaterial == null ? -1 : sr.sharedMaterial.renderQueue)
                               .Append(" matCol=").Append(MaterialColorStr(sr.sharedMaterial))
                               .Append(" texC=").Append(ReadTexCenter(sr.sprite))
                               .Append(" enabled=").Append(sr.enabled)
                               .Append(" ws=").Append(b.size.x.ToString("F4", CultureInfo.InvariantCulture)).Append("x").Append(b.size.y.ToString("F4", CultureInfo.InvariantCulture))
                               .Append(" c=").Append(b.center.x.ToString("F3", CultureInfo.InvariantCulture)).Append(",").Append(b.center.y.ToString("F3", CultureInfo.InvariantCulture))
                               .Append(" lscale=").Append(sr.transform.lossyScale.x.ToString("F4", CultureInfo.InvariantCulture)).Append(",")
                               .Append(sr.transform.lossyScale.y.ToString("F4", CultureInfo.InvariantCulture))
                               .Append(" localPos=").Append(sr.transform.localPosition.x.ToString("F3", CultureInfo.InvariantCulture)).Append(",").Append(sr.transform.localPosition.y.ToString("F3", CultureInfo.InvariantCulture))
                               .Append('\n');
                        }
                        ParticleSystemRenderer[] prs = last.GetComponentsInChildren<ParticleSystemRenderer>(true);
                        psb.Append("ParticleRenderers=").Append(prs.Length).Append('\n');
                        for (int i = 0; i < prs.Length; i++)
                        {
                            ParticleSystemRenderer pr = prs[i];
                            psb.Append("PR[").Append(i).Append("] go=").Append(pr.gameObject.name)
                               .Append(" order=").Append(pr.sortingOrder)
                               .Append(" enabled=").Append(pr.enabled)
                               .Append('\n');
                        }
                        string pp = Path.Combine(outdir, "portal.txt");
                        File.WriteAllText(pp, psb.ToString(), new UTF8Encoding(false));
                        Log("dumped portal -> " + pp);
                    }
                    catch (Exception e) { Log("dumpportal FAILED: " + e); }
                }

                int startTile = 0;
                for (int i = 0; i < nf; i++)
                {
                    if (ed.floors[i].entryTime <= startTime) startTile = i; else break;
                }
                Log("phase2: startTime=" + F(startTime) + " -> startTile=" + startTile + " entryTime=" + F(ed.floors[startTile].entryTime));

                try
                {
                    ed.selectedFloors.Clear();
                    ed.selectedFloors.Add(ed.floors[startTile]);
                    if (rFps > 0)
                    {
                        // AETC 的片段启动序列（Doc\ChartRendering.md「播放启动策略」）：
                        // SelectFloor + GCS.checkpointNum + RDC.auto=false → editor.Play()，
                        // 等官方 checkpoint 从 States.Checkpoint 切进 PlayerControl 再开始定帧、
                        // 这时才把 RDC.auto 打开（防开局跳砖/一帧追一串砖）。
                        ed.SelectFloor(ed.floors[startTile], false);
                        GCS.checkpointNum = startTile;
                        RDC.auto = false;
                        Log("phase2(RENDER): SelectFloor+checkpointNum=" + startTile + " auto=false, calling editor.Play()");
                        ed.Play();
                        RDC.auto = false;
                    }
                    else if (manualPlay)
                    {
                        ed.selectedFloors.Clear();
                        ed.selectedFloors.Add(ed.floors[0]);
                        ed.SelectFloor(ed.floors[0], false);
                        GCS.checkpointNum = 0;
                        RDC.auto = false;
                        Log("phase2(MANUAL): floor0 + checkpointNum=0 + auto=false -> 应进 States.Countdown");
                        ed.Play();
                    }
                    else
                    {
                        RDC.auto = true;
                        Log("phase2: RDC.auto=true, selectedFloors=[" + startTile + "], calling editor.Play()");
                        ed.Play();
                    }
                    didPlay = true;
                    phase2Played = true;   // 只有 Play() 之后才允许帧驱动锚定（否则会在载入画面上锚死）
                    phase = 3; phaseTime = now;
                }
                catch (Exception e) { Log("phase2 Play FAILED: " + e); }
                return;
            }
        }

        // 播放中：到点截图
        scrConductor c = scrConductor.instance;
        if (c == null) return;
        if (failQuit && !failQuitStarted)
        {
            scrController ctl = scrController.instance;
            if (ctl != null && (ctl.state == States.Fail || ctl.state == States.Fail2))
            {
                failQuitStarted = true;
                Log("FAIL hook: planet died, state=" + ctl.state + " song_t=" + F(c.songposition_minusi) + " -> quit");
                StartCoroutine(QuitAfter(0.6f));
            }
        }
        if (uiDump && !uiDumped) { uiDumped = true; try { DumpUIText(); } catch (Exception e) { Log("uidump FAILED: " + e); } }
        if (preCap && !c.hasSongStarted)
        {
            try
            {
                UnityEngine.UI.Text tc = null;
                UnityEngine.UI.Text[] ts1 = Resources.FindObjectsOfTypeAll<UnityEngine.UI.Text>();
                for (int i = 0; i < ts1.Length; i++)
                {
                    if (ts1[i] != null && ts1[i].gameObject != null && ts1[i].gameObject.name == "txtCountdown") { tc = ts1[i]; break; }
                }
                string txt = (tc != null && tc.text != null) ? tc.text : "";
                if (txt.Length > 0 && !preSeen.Contains(txt))
                {
                    preSeen.Add(txt);
                    Log("precap see '" + txt + "' at song_t=" + F(c.songposition_minusi) + " seen=" + preSeen.Count);
                    StartCoroutine(PreCapAt(txt, c.songposition_minusi, tc.fontSize, tc.color, tc.rectTransform));
                    if (preSeen.Count >= 5 || txt == RDString.Get("status.go")) StartCoroutine(QuitAfter(1.6f));
                }
            }
            catch (Exception e) { Log("precap FAILED: " + e.Message); }
        }
        if (!c.hasSongStarted) return;

        double t = c.songposition_minusi;

        if (nobloom) ForceNoBloom();
        if (noFilter) ForceNoFilter();
        if (noFlash) ForceNoFlash();
        if (noHom) ForceNoHom();
        if (killBg) ForceKillBg();
        if (killBig > 0f) ApplyKillBig();
        if (killObj.Count > 0 || offComp.Count > 0) ApplyKillObj();
        if (dumpFlash) DumpFlash();

        bool abWindow = (abFrom < 0.0) || (t >= abFrom && t <= abTo);
        if (abWindow && (ablate.Count > 0 || ablateSo.Count > 0 || ablateAny || ablateLayer.Count > 0 || killDeco || killAll || killMesh || meshList || meshFilter.Count > 0 || noPlanet || noSprite || noPart || killGlow || killSprite || paintCov > 0f || probeX >= 0f || probeIdxMin >= 0 || hideTex.Count > 0))
        {
            int n = ApplyAblation();
            if (n > 0 && ablateLogCount < 5) { Log("ablated " + n + " renderers at t=" + F(t)); ablateLogCount++; }
        }

        if (!renderMode && recStart >= 0.0 && recEnd > recStart && !capturing && t >= nextRec)
        {
            if (nextRec < recStart) nextRec = recStart;
            if (t < nextRec) return;
            if (t <= recEnd)
            {
                int i = recIdx;
                recIdx++;
                capturing = true;
                nextRec += 1.0 / recFps;
                if (nextRec <= t) nextRec = t + 1.0 / recFps;   // 掉帧时不追帧，按实时节奏往后排
                StartCoroutine(CaptureSeq(i, t));
                return;
            }
            if (t > recEnd)
            {
                Log("rec finished, frames=" + recIdx);
                if (exitAtEnd) { capturing = true; StartCoroutine(QuitSoon()); }
                recEnd = -1.0;
                return;
            }
        }

        if (dumpPlanets && t >= plNext)
        {
            DumpPlanetFrame(scrController.instance, t);
            plNext = t + 1.0 / Math.Max(1.0, plFps);
            if (plNext <= t) plNext = t + 1.0 / Math.Max(1.0, plFps);
        }

        if (!renderMode && shotIdx < shots.Count && t >= shots[shotIdx] && !capturing)
        {
            int i = shotIdx;
            shotIdx++;
            capturing = true;
            StartCoroutine(CaptureAt(i, t));
        }
    }

    // 行星逐帧真值（planets=1）：一张谱里 3 颗 → swirl → 回 2 颗的全过程都落盘。
    // 说明：
    //   · 坐标是 Unity 世界坐标，与我方 planet.cpp / PLANET.md 同一空间（Y 向上，单位=tileSize）。
    //   · swirlTween 是 scrPlanet.cs:93 的私有字段，只能反射读；原版在 scrPlanet.cs:1063/1075
    //     起手（foolSwirl ? 1 : 0.5），1069-1080 用 DOTween 把它推到 0/1，位置靠 Lerp(actual, opposite, swirlTween)。
    //   · numPlanets 取的是**当前砖**的累计值（scnGame.cs:625 每砖都写 floor4.numPlanets = num7），
    //     所以表里 numPlanets 从 2 变 3 的那一帧，就是 MultiPlanet 起效的砖。
    void DumpPlanetFrame(scrController ctl, double t)
    {
        try
        {
            if (ctl == null) return;
            var ps = ctl.planetarySystem;
            if (ps == null || ps.allPlanets == null) return;
            if (plW == null)
            {
                string p = Path.Combine(outdir, "planets.txt");
                plW = new StreamWriter(p, false);
                plW.AutoFlush = true;
                plW.WriteLine("# song_t,floor,numPlanets,chosen,isCW,speed,n,cx,cy,p0x,p0y,p1x,p1y,p2x,p2y,sw0,sw1,sw2,a0,sla0,a1,sla1,a2,sla2,ic0,ic1,ic2,phase,lh,crot,dm0,dm1,dm2,dd0,dd1,dd2,srot,pp0,pp1,pp2,st,ca0,ca1,ca2,pi0,pi1,pi2,ac0,ac1,ac2,av0,av1,av2,plh0,plh1,plh2,mn0,mn1,mn2,fent,fbeat,fea,fxa,fal,fsw,fnx,fpnp,fentp,fnxtp,swmn");
                Log("planets dump -> " + p);
            }
            if (fiSwirlTween == null)
                fiSwirlTween = typeof(scrPlanet).GetField("swirlTween",
                    System.Reflection.BindingFlags.Instance | System.Reflection.BindingFlags.NonPublic);

            List<scrPlanet> list = ps.allPlanets;
            int n = Math.Min(list.Count, 3);
            StringBuilder sb = new StringBuilder();
            sb.Append(t.ToString("F4", CultureInfo.InvariantCulture)).Append(',');
            scrFloor cf = ctl.currFloor;
            sb.Append(cf != null ? cf.seqID.ToString(CultureInfo.InvariantCulture) : "-1").Append(',');
            sb.Append(cf != null ? cf.numPlanets.ToString(CultureInfo.InvariantCulture) : "-1").Append(',');
            sb.Append(list.IndexOf(ps.chosenPlanet).ToString(CultureInfo.InvariantCulture)).Append(',');
            sb.Append(ps.isCW ? 1 : 0).Append(',');
            sb.Append(ps.speed.ToString("F4", CultureInfo.InvariantCulture)).Append(',');
            sb.Append(n.ToString(CultureInfo.InvariantCulture));
            // 当前砖的世界坐标（砖心）：判据用——2 颗时球绕砖心转，3 颗时球绕「砖心 + 0.5×方向」那颗枢轴转
            Vector3 cpos = cf != null ? cf.transform.position : Vector3.zero;
            sb.Append(',').Append(cpos.x.ToString("F4", CultureInfo.InvariantCulture));
            sb.Append(',').Append(cpos.y.ToString("F4", CultureInfo.InvariantCulture));
            for (int i = 0; i < 3; i++)
            {
                if (i < n)
                {
                    Vector3 v = list[i].transform.position;
                    sb.Append(',').Append(v.x.ToString("F4", CultureInfo.InvariantCulture));
                    sb.Append(',').Append(v.y.ToString("F4", CultureInfo.InvariantCulture));
                }
                else sb.Append(",,");
            }
            for (int i = 0; i < 3; i++)
            {
                if (i < n && fiSwirlTween != null)
                {
                    object o = fiSwirlTween.GetValue(list[i]);
                    sb.Append(',').Append(Convert.ToSingle(o).ToString("F4", CultureInfo.InvariantCulture));
                }
                else sb.Append(',');
            }
            // 每颗球自己的 angle / snappedLastAngle（scrPlanet.cs:37 公有字段、:161 只读属性）。
            // 这两列是「旋向速率」的直接真值，不用再从坐标反推。
            for (int i = 0; i < 3; i++)
            {
                if (i < n)
                {
                    double ang = list[i].angle * 180.0 / Math.PI;
                    double sla = list[i].snappedLastAngle * 180.0 / Math.PI;
                    sb.Append(',').Append(ang.ToString("F2", CultureInfo.InvariantCulture));
                    sb.Append(',').Append(sla.ToString("F2", CultureInfo.InvariantCulture));
                }
                else sb.Append(",,");
            }
            // 每颗球自己的 isChosen（scrPlanet.cs:173 公有属性）。判据：ps.chosenPlanet 是系统里那个指针，
            // scrPlanet.isChosen 是 Update_RefreshAngles 的门（:377 `!isChosen` 直接 return）—— 两者若不
            // 同源，就会出现「chosen 列指着某颗、但它的 angle 整砖不动」的现象（mp3E 砖 3/10 就是这样）。
            for (int i = 0; i < 3; i++)
            {
                if (i < n) sb.Append(',').Append(list[i].isChosen ? 1 : 0);
                else sb.Append(',');
            }
            // phase = num7（本砖内进度 0..1），用于反解 num / num4
            double phase = 0.0;
            if (cf != null && cf.nextfloor != null && cf.nextfloor.entryTime - cf.entryTime > 0.0)
                phase = (t - cf.entryTime) / (cf.nextfloor.entryTime - cf.entryTime);
            sb.Append(',').Append(phase.ToString("F5", CultureInfo.InvariantCulture));
            // lastHit 与 crotchetAtStart：scrPlanet.cs:383 的闭式 angle = sla + (songpos-lastHit)/crotchet*pi*speed*dir
            // 里除 speed 外还有这两个因子；砖 8 实测每拍只有 118.8° 而 speed 列写的是 1.0，必须直接看这两个。
            double lh = 0.0, crot = 0.0;
            try { if (ps.chosenPlanet != null && ps.chosenPlanet.player != null) lh = ps.chosenPlanet.player.lastHit; } catch { }
            try { if (scrConductor.instance != null) crot = scrConductor.instance.crotchetAtStart; } catch { }
            sb.Append(',').Append(lh.ToString("F5", CultureInfo.InvariantCulture));
            sb.Append(',').Append(crot.ToString("F5", CultureInfo.InvariantCulture));
            // dummyPlanets / dead / GCS.d_stationary：这三个是「chosen 的 angle 为什么整砖不动」的三个分支。
            //   :237 dummyPlanets → Update() 直接 return（连 :262 都不执行）
            //   :381 !GCS.d_stationary 才走闭式，否则只认方向键（角度冻住）
            //   dead 的球原版不跟新砖
            if (fiDummy == null)
                fiDummy = typeof(scrPlanet).GetField("dummyPlanets",
                    System.Reflection.BindingFlags.Instance | System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Public);
            for (int i = 0; i < 3; i++)
            {
                if (i < n && fiDummy != null)
                    sb.Append(',').Append(Convert.ToBoolean(fiDummy.GetValue(list[i])) ? 1 : 0);
                else sb.Append(',');
            }
            for (int i = 0; i < 3; i++)
            {
                if (i < n) sb.Append(',').Append(list[i].dead ? 1 : 0);
                else sb.Append(',');
            }
            // 整个行星系统的旋转：mp3I 砖 3 里两颗球在半径 1.5 上平滑绕砖心转、而它们各自的 angle 25 帧不变，
            // 唯一自洽的解释是「三角整体在转」。这里读 ps.transform 与每颗球 parent 的 eulerAngles.z。
            try
            {
                Transform syst = ps.transform;
                sb.Append(',').Append((syst != null ? syst.eulerAngles.z : 0f).ToString("F2", CultureInfo.InvariantCulture));
            }
            catch { sb.Append(','); }
            for (int i = 0; i < 3; i++)
            {
                try
                {
                    Transform par = (i < n && list[i].transform.parent != null) ? list[i].transform.parent : null;
                    sb.Append(',').Append((par != null ? par.eulerAngles.z : 0f).ToString("F2", CultureInfo.InvariantCulture));
                }
                catch { sb.Append(','); }
            }
            sb.Append(',').Append(GCS.d_stationary ? 1 : 0);
            // cosmeticAngle（scrPlanet 的字段）：:401 num = angle + cosmeticAngle，:2853 TweenCosmeticAngle。
            // 动机：mp3H 里 chosen 的 angle 整砖不动，但它的两颗搭档照样扫了 2.96 个单位 —— 说明驱动位移的
            // 是 num = angle + cosmeticAngle 里的另一半。这一列直接验它。
            if (fiCosmeticAngle == null)
                fiCosmeticAngle = typeof(scrPlanet).GetField("cosmeticAngle",
                    System.Reflection.BindingFlags.Instance | System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Public);
            for (int i = 0; i < 3; i++)
            {
                if (i < n && fiCosmeticAngle != null)
                {
                    double ca = Convert.ToSingle(fiCosmeticAngle.GetValue(list[i])) * 180.0 / Math.PI;
                    sb.Append(',').Append(ca.ToString("F2", CultureInfo.InvariantCulture));
                }
                else sb.Append(',');
            }
            // planetIndex / activeInHierarchy / availablePlanets.Contains：
            //   :537 GetMultiPlanet(planetIndex, i) 说明每颗球自带 planetIndex
            //   Update() 只在物体 active 时才被 Unity 调用 —— 停用槽位的 angle 会永远冻结
            //   availablePlanets（PlanetarySystem.cs:43-49）是「停在外面的备胎」，被放进去的球不参与逻辑
            if (fiPlanetIndex == null)
                fiPlanetIndex = typeof(scrPlanet).GetField("planetIndex",
                    System.Reflection.BindingFlags.Instance | System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Public);
            for (int i = 0; i < 3; i++)
            {
                if (i < n && fiPlanetIndex != null)
                    sb.Append(',').Append(Convert.ToInt32(fiPlanetIndex.GetValue(list[i])).ToString(CultureInfo.InvariantCulture));
                else sb.Append(',');
            }
            for (int i = 0; i < 3; i++)
            {
                if (i < n && list[i].gameObject != null) sb.Append(',').Append(list[i].gameObject.activeInHierarchy ? 1 : 0);
                else sb.Append(',');
            }
            for (int i = 0; i < 3; i++)
            {
                bool av = false;
                try { if (i < n && ps.availablePlanets != null) av = ps.availablePlanets.Contains(list[i]); } catch { }
                if (i < n) sb.Append(',').Append(av ? 1 : 0);
                else sb.Append(',');
            }
            // 每颗球自己的 lastHit（scrPlayer.cs:31 `public double lastHit`，:251 命中时写 scrFloor2.entryTime）
            // 与 movingToNext 身份（scrPlanet.cs:153 `private scrPlanet movingToNext`）：
            //   :383 angle = snappedLastAngle + (songpos - lastHit)/crotchet*pi*dir
            // 里三个输入量若都在走而 angle 冻结，只可能是 Update_RefreshAngles 根本没被调用（dummy/停用），
            // 或者位置压根不是由 angle 驱动的（:514 由「另一颗」写 movingToNext 的位置）。
            for (int i = 0; i < 3; i++)
            {
                double plh = 0.0;
                try { if (i < n && list[i].player != null) plh = list[i].player.lastHit; } catch { }
                sb.Append(',').Append(plh.ToString("F5", CultureInfo.InvariantCulture));
            }
            if (fiMovingToNext == null)
                fiMovingToNext = typeof(scrPlanet).GetField("movingToNext",
                    System.Reflection.BindingFlags.Instance | System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Public);
            for (int i = 0; i < 3; i++)
            {
                int mn = -1;
                try
                {
                    if (i < n && fiMovingToNext != null)
                    {
                        object o = fiMovingToNext.GetValue(list[i]);
                        scrPlanet spIn = o as scrPlanet;
                        if (spIn != null) mn = list.IndexOf(spIn);
                    }
                }
                catch { mn = -2; }
                sb.Append(',').Append(mn.ToString(CultureInfo.InvariantCulture));
            }
            // 本砖的时间/角度真值（scrFloor.cs:112-120）：判「我方谱面模型是否与原版同一条时间轴」。
            // 之前发现真值砖 2 只跨 0.069 s 而砖 3 跨 0.571 s，我方 ent/len 却是 0.25/0.75 —— 差在砖模型本身，
            // 不是行星公式。这 5 列直接给原版每块砖的 entryTime / beatTime / entryangle / exitangle / angleLength。
            try
            {
                if (cf != null)
                {
                    sb.Append(',').Append(cf.entryTime.ToString("F4", CultureInfo.InvariantCulture));
                    sb.Append(',').Append((cf.entryTimeAfterExtraBeats - cf.entryTime).ToString("F4", CultureInfo.InvariantCulture));
                    sb.Append(',').Append((cf.entryangle * 180.0 / Math.PI).ToString("F2", CultureInfo.InvariantCulture));
                    sb.Append(',').Append((cf.exitangle * 180.0 / Math.PI).ToString("F2", CultureInfo.InvariantCulture));
                    sb.Append(',').Append((cf.angleLength * 180.0 / Math.PI).ToString("F2", CultureInfo.InvariantCulture));
                }
                else sb.Append(",,,,,");
            }
            catch { sb.Append(",,,,,"); }
            // swirl 起手参数（scrPlanet.cs:1061-1081）：
            //   条件 3 条要看 floor.isSwirl / floor.nextfloor 是否为空 / 本砖与前砖 numPlanets；
            //   时长 num = nextfloor.entryTimePitchAdj - floor.entryTimePitchAdj（:1067），若为 0 则 DOTween 时长 0。
            //   还要看 movingToNext 到底是哪颗（:1063 写的是它，不是我方读数那颗）。
            try
            {
                if (cf != null)
                {
                    sb.Append(',').Append(cf.isSwirl ? 1 : 0);
                    sb.Append(',').Append(cf.nextfloor != null ? 1 : 0);
                    sb.Append(',').Append(cf.prevfloor != null ? cf.prevfloor.numPlanets.ToString(CultureInfo.InvariantCulture) : "-1");
                    sb.Append(',').Append(cf.entryTimePitchAdj.ToString("F4", CultureInfo.InvariantCulture));
                    sb.Append(',').Append(cf.nextfloor != null ? cf.nextfloor.entryTimePitchAdj.ToString("F4", CultureInfo.InvariantCulture) : "-1");
                    float swMn = -1f;
                    try
                    {
                        object oMn = fiMovingToNext.GetValue(ps.chosenPlanet);
                        scrPlanet cmn = oMn as scrPlanet;
                        if (cmn != null && fiSwirlTween != null) swMn = Convert.ToSingle(fiSwirlTween.GetValue(cmn));
                    }
                    catch { }
                    sb.Append(',').Append(swMn.ToString("F4", CultureInfo.InvariantCulture));
                }
                else sb.Append(",,,,,,");
            }
            catch { sb.Append(",,,,,,"); }
            plW.WriteLine(sb.ToString());
        }
        catch (Exception e) { Log("planets dump fail: " + e.Message); }
    }

    IEnumerator CaptureAt(int i, double tNow)
    {
        try { HideUmm(); } catch { }
        yield return new WaitForEndOfFrame();
        try { HideUmm(); } catch { }

        scrConductor c = scrConductor.instance;
        double t = (c != null) ? c.songposition_minusi : tNow;
        string stem = "o_" + shots[i].ToString("F2", CultureInfo.InvariantCulture).Replace('.', '_') + "_at" + t.ToString("F3", CultureInfo.InvariantCulture).Replace('.', '_');
        string basePath = Path.Combine(outdir, stem);

        if (dumpdeco) { try { DumpDecos(basePath + "_decos.txt", t); } catch (Exception e) { Log("dump fail: " + e.Message); } }
        if (dumpFloor) { try { DumpFloor(basePath + "_floor.txt"); } catch (Exception e) { Log("dumpfloor fail: " + e.Message); } }
        if (dumpMesh) { try { DumpMeshFloors(basePath + "_mesh.txt"); } catch (Exception e) { Log("meshdump fail: " + e.Message); } }
        if (dumpUvOff) { try { DumpUvOffsets(basePath + "_uvoff.txt"); } catch (Exception e) { Log("uvoffdump fail: " + e.Message); } }
        if (dumpbg) { try { DumpBg(basePath + "_bg.txt"); } catch (Exception e) { Log("dumpbg fail: " + e.Message); } }
        if (dumpall) { try { DumpAll(basePath + "_all.txt"); } catch (Exception e) { Log("dumpall fail: " + e.Message); } }
        if (dumpCamRT) { try { DumpCamRT(basePath + "_camrt.txt"); } catch (Exception e) { Log("dumpcamrt fail: " + e.Message); } }
        try { DumpCamera(basePath + "_cam.txt", t); } catch (Exception e) { Log("cam dump fail: " + e.Message); }
        try { DumpFilters(basePath + "_filters.txt", t); } catch (Exception e) { Log("filter dump fail: " + e.Message); }

        try {
            Camera mc = null;
            foreach (Camera cc0 in Camera.allCameras) { if (cc0 != null && cc0.name.IndexOf("Cam", System.StringComparison.OrdinalIgnoreCase) >= 0) { mc = cc0; break; } }
            if (mc == null && Camera.main != null) mc = Camera.main;
            if (mc != null) Log(string.Format("CAMPX t={0:F3} screen={1}x{2} rect={3:F0},{4:F0},{5:F0},{6:F0} ortho={7:F3} aspect={8:F3} name={9}",
                t, Screen.width, Screen.height, mc.pixelRect.x, mc.pixelRect.y, mc.pixelRect.width, mc.pixelRect.height, mc.orthographicSize, mc.aspect, mc.name));
        } catch (System.Exception e0) { Log("CAMPX fail " + e0.Message); }
        int w = Screen.width, h = Screen.height;
        Texture2D tex = new Texture2D(w, h, TextureFormat.RGB24, false);
        try
        {
            tex.ReadPixels(new Rect(0f, 0f, (float)w, (float)h), 0, 0);
            tex.Apply();
            if (srgbEncode)
            {
                Color32[] px = tex.GetPixels32();
                for (int k = 0; k < px.Length; k++)
                {
                    px[k].r = Enc8(px[k].r); px[k].g = Enc8(px[k].g); px[k].b = Enc8(px[k].b);
                }
                tex.SetPixels32(px);
                tex.Apply();
            }
            if (rawFormat)
            {
                byte[] raw = tex.GetRawTextureData();
                File.WriteAllBytes(basePath + ".raw", raw);
                File.WriteAllText(basePath + ".raw.txt", w + " " + h + " RGB24 " + F(t));
                Log("captured " + stem + ".raw  " + w + "x" + h + "  song_t=" + F(t) + "  bytes=" + raw.Length);
            }
            else
            {
                byte[] png = tex.EncodeToPNG();
                File.WriteAllBytes(basePath + ".png", png);
                Log("captured " + stem + ".png  " + w + "x" + h + "  song_t=" + F(t) + "  bytes=" + png.Length);
            }
        }
        catch (Exception e) { Log("capture FAILED at " + F(t) + ": " + e.Message); }
        UnityEngine.Object.Destroy(tex);
        capturing = false;

        if (i == shots.Count - 1)
        {
            Log("all shots done");
            if (exitAtEnd) { yield return new WaitForSeconds(0.5f); Application.Quit(); }
        }
    }

    // 倒计时前截帧：只在 txtCountdown.text 变化时抓一张，附带字号/颜色/矩形，供文字子系统对拍
    IEnumerator PreCapAt(string label, double tNow, int fontSize, Color color, RectTransform rt)
    {
        yield return new WaitForEndOfFrame();
        string safe = label.Replace("!", "_").Replace(" ", "_");
        if (safe.Length > 12) safe = safe.Substring(0, 12);
        string basePath = Path.Combine(outdir, "pre_" + safe);
        try
        {
            string info = "# precap label=" + label + "  song_t=" + F(tNow) + "  fontsize=" + fontSize
                + "  color=" + F(color.r) + "," + F(color.g) + "," + F(color.b) + "," + F(color.a)
                + "  screen=" + Screen.width + "x" + Screen.height;
            if (rt != null)
            {
                Vector3[] wc = new Vector3[4]; rt.GetWorldCorners(wc);
                info += "  world=" + F(wc[0].x) + "," + F(wc[0].y) + "," + F(wc[2].x) + "," + F(wc[2].y)
                      + "  sizeDelta=" + F(rt.sizeDelta.x) + "," + F(rt.sizeDelta.y)
                      + "  lossyScale=" + F(rt.lossyScale.x) + "," + F(rt.lossyScale.y);
            }
            File.AppendAllText(Path.Combine(outdir, "precap.txt"), info + "\n");
        }
        catch (Exception e) { Log("precap info fail " + e.Message); }
        int w = Screen.width, h = Screen.height;
        Texture2D tex = new Texture2D(w, h, TextureFormat.RGB24, false);
        try
        {
            tex.ReadPixels(new Rect(0f, 0f, (float)w, (float)h), 0, 0);
            tex.Apply();
            if (srgbEncode)
            {
                Color32[] px = tex.GetPixels32();
                for (int k = 0; k < px.Length; k++) { px[k].r = Enc8(px[k].r); px[k].g = Enc8(px[k].g); px[k].b = Enc8(px[k].b); }
                tex.SetPixels32(px); tex.Apply();
            }
            byte[] png = tex.EncodeToPNG();
            File.WriteAllBytes(basePath + ".png", png);
            Log("precap '" + label + "' -> " + basePath + ".png  w=" + w + " h=" + h + " bytes=" + png.Length);
        }
        catch (Exception e) { Log("precap capture FAILED: " + e.Message); }
        UnityEngine.Object.Destroy(tex);
    }

    IEnumerator QuitSoon()
    {
        Log("QuitSoon: 某条退出路径触发（0.5s 后 Quit）");
        yield return new WaitForSeconds(0.5f);
        Application.Quit();
    }

    IEnumerator QuitAfter(float sec)
    {
        yield return new WaitForSeconds(sec);
        Log("precap done -> quit");
        Application.Quit();
    }

    // 连续录制：按 recfps 抓帧，文件名带真实 song_t 便于逐帧对齐
    IEnumerator CaptureSeq(int i, double tNow)
    {
        yield return new WaitForEndOfFrame();

        scrConductor c = scrConductor.instance;
        double t = (c != null) ? c.songposition_minusi : tNow;
        string stem = "seq_" + i.ToString("D5", CultureInfo.InvariantCulture) + "_at" + t.ToString("F3", CultureInfo.InvariantCulture).Replace('.', '_');
        string basePath = Path.Combine(outdir, stem);

        int w = Screen.width, h = Screen.height;
        Texture2D tex = new Texture2D(w, h, TextureFormat.RGB24, false);
        try
        {
            tex.ReadPixels(new Rect(0f, 0f, (float)w, (float)h), 0, 0);
            tex.Apply();
            if (srgbEncode)
            {
                Color32[] px = tex.GetPixels32();
                for (int k = 0; k < px.Length; k++)
                {
                    px[k].r = Enc8(px[k].r); px[k].g = Enc8(px[k].g); px[k].b = Enc8(px[k].b);
                }
                tex.SetPixels32(px);
                tex.Apply();
            }
            if (rawFormat)
            {
                byte[] raw = tex.GetRawTextureData();
                File.WriteAllBytes(basePath + ".raw", raw);
                File.WriteAllText(basePath + ".raw.txt", w + " " + h + " RGB24 " + F(t));
            }
            else
            {
                byte[] png = tex.EncodeToPNG();
                File.WriteAllBytes(basePath + ".png", png);
            }
            if (i % 10 == 0) Log("seq " + stem + "  " + w + "x" + h);
        }
        catch (Exception e) { Log("seq capture FAILED at " + F(t) + ": " + e.Message); }
        UnityEngine.Object.Destroy(tex);
        capturing = false;
    }

    System.Collections.Generic.List<Camera> allCams = new System.Collections.Generic.List<Camera>();

    Camera PickCam()
    {
        // 6.334：编辑器场景里同时存在多个 1920x1080 的 enabled 相机（Editor 场景视图 /
        // OverlayCam / BGStaticCam / BGMovingCam / 游戏主相机）。旧逻辑“面积最大”会按
        // Camera.allCameras 的顺序撞上编辑器相机，cam.txt 的 pos/rot 根本不是游戏主相机
        // （t52 曾读到 pos=62.79，与我方 42.03 差 20 格，属取证错误）。
        // 游戏主相机只有一个：scrCamera.instance.camobj（scnGame 里 depth=-1 的 "Camera"）。
        try
        {
            if (scrCamera.instance != null && scrCamera.instance.camobj != null
                && scrCamera.instance.camobj.enabled)
                return scrCamera.instance.camobj;
        }
        catch (Exception) { }
        allCams.Clear();
        Camera best = null;
        int bestArea = -1;
        Camera[] cams = Camera.allCameras;
        for (int i = 0; i < cams.Length; i++)
        {
            Camera c = cams[i];
            if (c == null || !c.enabled) continue;
            if (c.name == "Camera") return c;
            int area = c.pixelWidth * c.pixelHeight;
            if (area > bestArea) { bestArea = area; best = c; }
        }
        if (best == null) best = Camera.main;
        return best;
    }

    // 折角真值：逐砖 dump FloorMesh 的输入/中间量 + 生成后的网格顶点（局部坐标）
    // 6.483：dump _UV2Offset。SRC scrFloor.cs:27 static List<Vector4> randomOffsets，
    //   :673-680 每块砖 SetVector("_UV2Offset", randomOffsets[seqID])；RandomVector() = ADOBase.cs:185
    //   randomFloat×4 = UnityEngine.Random.value(0..1)；着色器只取 .z/.w 当二维偏移（floormesh_ps L47）。
    // 6.484: 把材质贴图原样导出（消除「我们的素材是否与原版一致」这一未知）
    void DumpTexture(Texture src, string path)
    {
        if (src == null) return;
        int w = src.width, h = src.height;
        RenderTexture rt = RenderTexture.GetTemporary(w, h, 0, RenderTextureFormat.ARGB32, RenderTextureReadWrite.Linear);
        RenderTexture prev = RenderTexture.active;
        Graphics.Blit(src, rt);
        RenderTexture.active = rt;
        Texture2D t2 = new Texture2D(w, h, TextureFormat.RGBA32, false, true);
        t2.ReadPixels(new Rect(0f, 0f, (float)w, (float)h), 0, 0);
        t2.Apply();
        RenderTexture.active = prev;
        RenderTexture.ReleaseTemporary(rt);
        File.WriteAllBytes(path, t2.EncodeToPNG());
        UnityEngine.Object.Destroy(t2);
        Log("texdump -> " + path + "  " + w + "x" + h);
    }

    void DumpUvOffsets(string path)
    {
        StringBuilder sb = new StringBuilder();
        sb.Append("# _UV2Offset dump (scrFloor.cs:673-680)\n");
        try
        {
            var list = scrFloor.randomOffsets;
            sb.Append("count=").Append(list == null ? 0 : list.Count).Append('\n');
            if (list != null)
                for (int i = 0; i < list.Count; i++)
                {
                    Vector4 v = list[i];
                    sb.Append("O ").Append(i)
                      .Append(' ').Append(F6(v.x)).Append(' ').Append(F6(v.y))
                      .Append(' ').Append(F6(v.z)).Append(' ').Append(F6(v.w)).Append('\n');
                }
        }
        catch (Exception e) { sb.Append("# randomOffsets fail ").Append(e.Message).Append('\n'); }
        try
        {
            if (ADOBase.lm != null && ADOBase.lm.listFloors != null)
            {
                var floors = ADOBase.lm.listFloors;
                sb.Append("floors=").Append(floors.Count).Append('\n');
                for (int i = 0; i < floors.Count; i++)
                {
                    scrFloor f = floors[i];
                    if (f == null) { sb.Append("F ").Append(i).Append(" null\n"); continue; }
                    Vector4 m = Vector4.zero; int has = 0;
                    try
                    {
                        Renderer r = (f.floorRenderer != null) ? f.floorRenderer.renderer : null;
                        Material mt = (r != null) ? r.material : null;
                        if (mt != null && mt.HasProperty("_UV2Offset")) { m = mt.GetVector("_UV2Offset"); has = 1; }
                    }
                    catch { }
                    sb.Append("F ").Append(i).Append(" seq=").Append(f.seqID).Append(" off=")
                      .Append(F(m.x)).Append(',').Append(F(m.y)).Append(',')
                      .Append(F(m.z)).Append(',').Append(F(m.w))
                      .Append(" has=").Append(has).Append('\n');
                    if (i == 0)
                    {
                        try
                        {
                            Renderer r = (f.floorRenderer != null) ? f.floorRenderer.renderer : null;
                            Material mt = (r != null) ? r.material : null;
                            if (mt != null)
                            {
                                foreach (string tn in new string[] { "_MainTex", "_TileTex", "_PerlinTex" })
                                {
                                    if (!mt.HasProperty(tn)) continue;
                                    Texture tx = mt.GetTexture(tn);
                                    if (tx == null) { sb.Append("M tex ").Append(tn).Append(" null\n"); continue; }
                                    sb.Append("M tex ").Append(tn).Append(' ').Append(tx.name)
                                      .Append(' ').Append(tx.width).Append('x').Append(tx.height).Append('\n');
                                    if (tn == "_TileTex") { try { DumpTexture(tx, path + "_tiletex.png"); } catch (Exception ee) { Log("tiletex dump fail " + ee.Message); } }
                                    if (tn == "_PerlinTex") { try { DumpTexture(tx, path + "_perlintex.png"); } catch (Exception ee) { Log("perlintex dump fail " + ee.Message); } }
                                }
                                foreach (string fn in new string[] { "_TileScale", "_PerlinScale", "_PerlinStrength", "_ShadowTune", "_TextureRatio", "_Inset", "_Alpha", "_IconAngle" })
                                {
                                    if (!mt.HasProperty(fn)) continue;
                                    sb.Append("M f ").Append(fn).Append('=').Append(F(mt.GetFloat(fn))).Append('\n');
                                }
                                Color tc = mt.HasProperty("_Tint") ? mt.GetColor("_Tint") : Color.white;
                                Color cc = mt.HasProperty("_Color") ? mt.GetColor("_Color") : Color.white;
                                sb.Append("M c _Tint=").Append(F(tc.r)).Append(',').Append(F(tc.g)).Append(',').Append(F(tc.b)).Append(',').Append(F(tc.a)).Append('\n');
                                sb.Append("M c _Color=").Append(F(cc.r)).Append(',').Append(F(cc.g)).Append(',').Append(F(cc.b)).Append(',').Append(F(cc.a)).Append('\n');
                                sb.Append("M shader=").Append(mt.shader != null ? mt.shader.name : "?").Append('\n');
                                // 6.485: 全属性表（名字/类型取自 floormesh_meta.json 的 Properties 表）
                                try
                                {
                                    string[,] props = new string[,] {
                                        {"_Active","f"},{"_IconFlipped","f"},{"_AbsoluteInset","f"},{"_Sprite","f"},
                                        {"_TileScale","f"},{"_PerlinScale","f"},{"_PerlinStrength","f"},{"_ShadowTune","f"},
                                        {"_Tint","c"},{"_Color","c"},{"_CommentColor","c"},
                                        {"_IconAngle","f"},{"_IconScale","f"},{"_IconColor","c"},
                                        {"_UV2Offset","v"},{"_Flash","f"},{"_FlashColor","f"},{"_TextureRatio","f"},
                                        {"_Alpha","f"},{"_ShadowColor","c"},{"_Inset","f"},{"PixelSnap","f"} };
                                    for (int pi = 0; pi < props.GetLength(0); pi++)
                                    {
                                        string pn = props[pi, 0];
                                        if (!mt.HasProperty(pn)) { sb.Append("P ").Append(pn).Append(" absent\n"); continue; }
                                        string kd = props[pi, 1];
                                        if (kd == "f") sb.Append("P ").Append(pn).Append(" f=").Append(F(mt.GetFloat(pn))).Append('\n');
                                        else if (kd == "v")
                                        {
                                            Vector4 v4 = mt.GetVector(pn);
                                            sb.Append("P ").Append(pn).Append(" v=").Append(F(v4.x)).Append(',').Append(F(v4.y)).Append(',').Append(F(v4.z)).Append(',').Append(F(v4.w)).Append('\n');
                                        }
                                        else
                                        {
                                            Color c4 = mt.GetColor(pn);
                                            sb.Append("P ").Append(pn).Append(" c=").Append(F(c4.r)).Append(',').Append(F(c4.g)).Append(',').Append(F(c4.b)).Append(',').Append(F(c4.a)).Append('\n');
                                        }
                                    }
                                }
                                catch (Exception e5) { sb.Append("# P fail ").Append(e5.Message).Append('\n'); }
                            }
                            Mesh me = (f.floorRenderer != null && f.floorRenderer.renderer != null) ? f.floorRenderer.renderer.GetComponent<MeshFilter>() != null ? f.floorRenderer.renderer.GetComponent<MeshFilter>().sharedMesh : null : null;
                            if (me != null)
                            {
                                sb.Append("M mesh=").Append(me.name).Append(' ').Append(me.vertexCount).Append(" verts\n");
                                Vector2[] uv0 = me.uv, uv1 = me.uv2;
                                if (uv0 != null && uv0.Length > 0)
                                {
                                    float x0 = float.MaxValue, x1 = float.MinValue, y0 = float.MaxValue, y1 = float.MinValue;
                                    for (int k = 0; k < uv0.Length; k++) { x0 = Mathf.Min(x0, uv0[k].x); x1 = Mathf.Max(x1, uv0[k].x); y0 = Mathf.Min(y0, uv0[k].y); y1 = Mathf.Max(y1, uv0[k].y); }
                                    sb.Append("M uv0 range ").Append(F(x0)).Append("..").Append(F(x1)).Append(" , ").Append(F(y0)).Append("..").Append(F(y1)).Append('\n');
                                }
                                if (uv1 != null && uv1.Length > 0)
                                {
                                    float x0 = float.MaxValue, x1 = float.MinValue, y0 = float.MaxValue, y1 = float.MinValue;
                                    for (int k = 0; k < uv1.Length; k++) { x0 = Mathf.Min(x0, uv1[k].x); x1 = Mathf.Max(x1, uv1[k].x); y0 = Mathf.Min(y0, uv1[k].y); y1 = Mathf.Max(y1, uv1[k].y); }
                                    sb.Append("M uv1 range ").Append(F(x0)).Append("..").Append(F(x1)).Append(" , ").Append(F(y0)).Append("..").Append(F(y1)).Append('\n');
                                }
                            }
                        }
                        catch (Exception e2) { sb.Append("# M fail ").Append(e2.Message).Append('\n'); }
                    }
                }
            }
        }
        catch (Exception e) { sb.Append("# floors fail ").Append(e.Message).Append('\n'); }
        File.WriteAllText(path, sb.ToString(), new UTF8Encoding(false));
        Log("uvoffdump -> " + path);
    }

    void DumpMeshFloors(string path)
    {
        StringBuilder sb = new StringBuilder();
        sb.Append("# FloorMesh dump\n");
        if (ADOBase.lm == null) { sb.Append("# no lm\n"); File.WriteAllText(path, sb.ToString(), new UTF8Encoding(false)); return; }
        var floors = ADOBase.lm.listFloors;
        sb.Append("floors=").Append(floors == null ? 0 : floors.Count).Append('\n');
        if (floors == null) { File.WriteAllText(path, sb.ToString(), new UTF8Encoding(false)); return; }
        for (int i = 0; i < floors.Count; i++)
        {
            scrFloor f = floors[i];
            if (f == null) continue;
            sb.Append("F ").Append(i)
              .Append(" entry=").Append(F((float)f.entryangle))
              .Append(" exit=").Append(F((float)f.exitangle))
              .Append(" midspin=").Append(f.midSpin ? 1 : 0).Append('\n');
            FloorRenderer fr = f.floorRenderer;
            FloorMeshRenderer fmr = fr as FloorMeshRenderer;
            if (fmr == null || fmr.floorMesh == null) { sb.Append("  mesh=-none-\n"); continue; }
            FloorMesh fm = fmr.floorMesh;
            Type tF = typeof(FloorMesh);
            const BindingFlags BF = BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Instance;
            string[] flds = { "angle0", "angle1", "width", "length", "shortAngle", "cornerCenterRadius",
                              "cornerCenterApothem", "curvatureSliceAngle", "angleDifference",
                              "insetDistance0", "insetDistance1", "insetDistance2", "cornerPointIndex",
                              "pathOverlaps", "cornerRaysIntersectBeforeSpikes" };
            sb.Append("  f:");
            for (int k = 0; k < flds.Length; k++)
            {
                FieldInfo fi = tF.GetField(flds[k], BF);
                if (fi == null) continue;
                object v2 = null;
                try { v2 = fi.GetValue(fm); } catch { }
                if (v2 == null) continue;
                sb.Append(' ').Append(flds[k]).Append('=');
                if (v2 is float) sb.Append(((float)v2).ToString("F5", CultureInfo.InvariantCulture));
                else if (v2 is bool) sb.Append(((bool)v2) ? 1 : 0);
                else sb.Append(v2.ToString());
            }
            sb.Append('\n');
            MeshFilter mf = fm.GetComponent<MeshFilter>();
            Mesh mesh = (mf != null) ? mf.sharedMesh : null;
            if (mesh == null) { sb.Append("  verts=-none-\n"); continue; }
            Vector3[] vs = mesh.vertices;
            sb.Append("  nv=").Append(vs.Length).Append(" nt=").Append(mesh.triangles.Length / 3).Append(" verts=");
            int lim = Math.Min(vs.Length, 512);   // 6.500：折角砖裙边圆弧有 60+ 点，40 会截断
            for (int k = 0; k < lim; k++)
            {
                if (k > 0) sb.Append(';');
                sb.Append(vs[k].x.ToString("F4", CultureInfo.InvariantCulture)).Append(',')
                  .Append(vs[k].y.ToString("F4", CultureInfo.InvariantCulture));
            }
            sb.Append('\n');
            // uvmap：每顶点 (x,y,uv.x,uv.y,uv2.x,uv2.y) —— 用来还原原版砖面/边缘环
            // 到底采的是哪套纹理坐标（6.470：缝带噪点必须靠真值 UV 才能复刻）
            if (dumpUv)
            {
                Vector2[] uvs = mesh.uv;
                Vector2[] uv2 = mesh.uv2;
                int limU = Math.Min(vs.Length, 200);
                sb.Append("  uvmap n=").Append(limU).Append('\n');
                for (int k = 0; k < limU; k++)
                {
                    sb.Append("    u").Append(k).Append('=')
                      .Append(vs[k].x.ToString("F4", CultureInfo.InvariantCulture)).Append(',')
                      .Append(vs[k].y.ToString("F4", CultureInfo.InvariantCulture));
                    if (uvs != null && k < uvs.Length)
                        sb.Append(' ').Append(uvs[k].x.ToString("F4", CultureInfo.InvariantCulture)).Append(',')
                          .Append(uvs[k].y.ToString("F4", CultureInfo.InvariantCulture));
                    else sb.Append(" -,-");
                    if (uv2 != null && k < uv2.Length)
                        sb.Append(' ').Append(uv2[k].x.ToString("F4", CultureInfo.InvariantCulture)).Append(',')
                          .Append(uv2[k].y.ToString("F4", CultureInfo.InvariantCulture));
                    else sb.Append(" -,-");
                    sb.Append('\n');
                }
            }
            // matdump：材质真值 —— 6.471 要判定「砖缝暗线/噪点」到底由谁画：
            //   PS 里 base=min(_ShadowTune*rim + perlin³,1)、_Inset 决定 rim 是否采样，
            //   _UV2Offset 是每块砖的贴图随机偏移/旋转，_FlashColor.a>0 才会画出阴影裙边。
            if (dumpMat)
            {
                Renderer rner = fm.GetComponent<Renderer>();
                Material mat = (rner != null) ? rner.sharedMaterial : null;
                int sid = -1; try { sid = f.seqID; } catch { }
                sb.Append("  mat: seqID=").Append(sid);
                if (rner != null) sb.Append(" sortOrder=").Append(rner.sortingOrder)
                                     .Append(" layer=").Append(rner.sortingLayerName);
                if (mat == null) { sb.Append(" -none-\n"); }
                else
                {
                    sb.Append(" queue=").Append(mat.renderQueue)
                      .Append(" name=").Append(mat.name)
                      .Append(" shader=").Append(mat.shader != null ? mat.shader.name : "-");
                    sb.Append('\n');
                    string[] fl = { "_TileScale", "_TextureRatio", "_PerlinScale", "_PerlinStrength", "_ShadowTune",
                                    "_Inset", "_AbsoluteInset", "_Alpha", "_Active", "_Flash", "_IconScale", "_IconAngle" };
                    sb.Append("    f:");
                    for (int k = 0; k < fl.Length; k++)
                    {
                        if (!mat.HasProperty(fl[k])) continue;
                        sb.Append(' ').Append(fl[k]).Append('=').Append(mat.GetFloat(fl[k]).ToString("F4", CultureInfo.InvariantCulture));
                    }
                    sb.Append('\n');
                    string[] cl = { "_ShadowColor", "_Tint", "_Color", "_FlashColor", "_CommentColor", "_IconColor" };
                    sb.Append("    c:");
                    for (int k = 0; k < cl.Length; k++)
                    {
                        if (!mat.HasProperty(cl[k])) continue;
                        Color cc = mat.GetColor(cl[k]);
                        sb.Append(' ').Append(cl[k]).Append('=').Append(C(cc));
                    }
                    sb.Append('\n');
                    string[] vl = { "_UV2Offset", "_TileTex_ST", "_MainTex_ST" };
                    sb.Append("    v:");
                    for (int k = 0; k < vl.Length; k++)
                    {
                        if (!mat.HasProperty(vl[k])) continue;
                        Vector4 vv = mat.GetVector(vl[k]);
                        sb.Append(' ').Append(vl[k]).Append('=')
                          .Append(vv.x.ToString("F4", CultureInfo.InvariantCulture)).Append(',')
                          .Append(vv.y.ToString("F4", CultureInfo.InvariantCulture)).Append(',')
                          .Append(vv.z.ToString("F4", CultureInfo.InvariantCulture)).Append(',')
                          .Append(vv.w.ToString("F4", CultureInfo.InvariantCulture));
                    }
                    sb.Append('\n');
                    string[] tl = { "_MainTex", "_TileTex", "_PerlinTex", "_IconTex" };
                    sb.Append("    t:");
                    for (int k = 0; k < tl.Length; k++)
                    {
                        if (!mat.HasProperty(tl[k])) continue;
                        Texture tx = mat.GetTexture(tl[k]);
                        sb.Append(' ').Append(tl[k]).Append('=').Append(tx != null ? (tx.name + "(" + tx.width + "x" + tx.height + ")") : "-");
                    }
                    sb.Append('\n');
                }
            }
        }
        File.WriteAllText(path, sb.ToString(), new UTF8Encoding(false));
        Log("meshdump -> " + path);
    }

    void DumpFilters(string path, double t)
    {
        if (orderDump) DumpCmpMats();
        StringBuilder sb = new StringBuilder();
        sb.Append("# song_t=").Append(F(t)).Append('\n');
        sb.Append("## colorSpace\n").Append("activeColorSpace=").Append(QualitySettings.activeColorSpace)
          .Append(" activeQuality=").Append(QualitySettings.names[QualitySettings.GetQualityLevel()])
          .Append(" vSync=").Append(QualitySettings.vSyncCount)
          .Append(" aa=").Append(QualitySettings.antiAliasing).Append('\n');
        sb.Append("## cameraComponents\n");
        Camera[] allc = Camera.allCameras;
        for (int ci = 0; ci < allc.Length; ci++)
        {
            Camera cm0 = allc[ci];
            if (cm0 == null) continue;
            sb.Append("CAM ").Append(cm0.name).Append(" depth=").Append(F(cm0.depth)).Append(" hdr=").Append(cm0.allowHDR)
              .Append(" msaa=").Append(cm0.allowMSAA).Append(" path=").Append(cm0.actualRenderingPath)
              .Append(" clear=").Append(cm0.clearFlags).Append(" bg=").Append(cm0.backgroundColor.r.ToString("F3", CultureInfo.InvariantCulture)).Append(',')
              .Append(cm0.backgroundColor.g.ToString("F3", CultureInfo.InvariantCulture)).Append(',')
              .Append(cm0.backgroundColor.b.ToString("F3", CultureInfo.InvariantCulture)).Append('\n');
            Component[] cps = cm0.GetComponents<Component>();
            for (int cj = 0; cj < cps.Length; cj++)
            {
                Component cp0 = cps[cj];
                if (cp0 == null) { sb.Append("  -null-\n"); continue; }
                MonoBehaviour mb0 = cp0 as MonoBehaviour;
                sb.Append("  ").Append(cp0.GetType().Name).Append(" en=").Append(mb0 != null ? mb0.enabled.ToString() : "?")
                  .Append(" go=").Append(cp0.gameObject.name).Append('\n');
                // 6.424：CameraFilterPack_*（Advanced，不在 v.filterToComp 里）也要打字段与材质浮点
                if (cp0.GetType().Name.StartsWith("CameraFilterPack_", StringComparison.Ordinal))
                {
                    Type tA = cp0.GetType();
                    FieldInfo[] fa = tA.GetFields(System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance);
                    sb.Append("    f:");
                    int nfa = 0;
                    for (int k = 0; k < fa.Length && nfa < 16; k++)
                    {
                        if (fa[k].FieldType != typeof(float)) continue;
                        float va;
                        try { va = (float)fa[k].GetValue(cp0); } catch { continue; }
                        sb.Append(' ').Append(fa[k].Name).Append('=').Append(va.ToString("F4", CultureInfo.InvariantCulture));
                        nfa++;
                    }
                    sb.Append('\n');
                    Material matA = null;
                    try
                    {
                        FieldInfo mfa = tA.GetField("SCMaterial", System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance);
                        if (mfa != null) matA = mfa.GetValue(cp0) as Material;
                    }
                    catch { matA = null; }
                    if (matA != null && matA.shader != null)
                    {
                        sb.Append("    m:").Append(matA.shader.name);
                        int pA = 0;
                        try { pA = matA.shader.GetPropertyCount(); } catch { pA = 0; }
                        for (int k = 0; k < pA; k++)
                        {
                            UnityEngine.Rendering.ShaderPropertyType ptA;
                            try { ptA = matA.shader.GetPropertyType(k); } catch { continue; }
                            string pnA;
                            try { pnA = matA.shader.GetPropertyName(k); } catch { continue; }
                            if (ptA == UnityEngine.Rendering.ShaderPropertyType.Float)
                            {
                                float fA2;
                                try { fA2 = matA.GetFloat(pnA); } catch { continue; }
                                sb.Append(' ').Append(pnA).Append('=').Append(fA2.ToString("F4", CultureInfo.InvariantCulture));
                            }
                            else if (ptA == UnityEngine.Rendering.ShaderPropertyType.Vector)
                            {
                                Vector4 vA;
                                try { vA = matA.GetVector(pnA); } catch { continue; }
                                sb.Append(' ').Append(pnA).Append("=(").Append(vA.x.ToString("F4", CultureInfo.InvariantCulture))
                                  .Append(',').Append(vA.y.ToString("F4", CultureInfo.InvariantCulture))
                                  .Append(',').Append(vA.z.ToString("F4", CultureInfo.InvariantCulture))
                                  .Append(',').Append(vA.w.ToString("F4", CultureInfo.InvariantCulture)).Append(')');
                            }
                        }
                        string[] candA = new string[] { "_TimeX", "_Value", "_Value2", "_Value3", "_Value4", "_Distortion", "_DotSize", "_ScreenResolution", "_Fade", "_Intensity", "_Speed" };
                        for (int k = 0; k < candA.Length; k++)
                        {
                            float cA;
                            try { cA = matA.GetFloat(candA[k]); } catch { continue; }
                            if (Math.Abs(cA) > 1e-9f) sb.Append("  u.").Append(candA[k]).Append('=').Append(cA.ToString("F4", CultureInfo.InvariantCulture));
                        }
                        sb.Append('\n');
                    }
                }
            }
            RenderTexture rt0 = cm0.targetTexture;
            sb.Append("  targetTex=").Append(rt0 == null ? "-" : rt0.format + " " + rt0.width + "x" + rt0.height).Append('\n');
        }
        sb.Append("## renderSettings\n").Append("ambientMode=").Append(RenderSettings.ambientMode).Append(" fog=").Append(RenderSettings.fog).Append('\n');
        scrVfxPlus v = scrVfxPlus.instance;
        if (v == null) { sb.Append("# no scrVfxPlus\n"); File.WriteAllText(path, sb.ToString()); return; }
        sb.Append("## filterToComp\n");
        foreach (KeyValuePair<Filter, MonoBehaviour> kv in v.filterToComp)
        {
            string extra = "";
            ffxBloomPlus fb = kv.Value as ffxBloomPlus;
            if (fb != null)
            {
                extra = " enableBloom=" + fb.enableBloom + " th=" + F(fb.threshold) + " int=" + F(fb.intensity) + " col=" + fb.color.r.ToString("F2", CultureInfo.InvariantCulture) + "/" + fb.color.g.ToString("F2", CultureInfo.InvariantCulture) + "/" + fb.color.b.ToString("F2", CultureInfo.InvariantCulture);
            }
            sb.Append(kv.Key.ToString()).Append('\t').Append(kv.Value == null ? "null" : kv.Value.GetType().Name).Append("\tenabled=").Append(kv.Value != null && kv.Value.enabled).Append(extra).Append('\n');
        }
        sb.Append("## filterCurrIntensity\n");
        foreach (KeyValuePair<Filter, float> kv in v.filterCurrIntensity)
        {
            sb.Append(kv.Key.ToString()).Append('\t').Append(F(kv.Value)).Append('\n');
        }
        sb.Append("## videoBloom\n");
        UnityEngine.Object[] vbs = Resources.FindObjectsOfTypeAll(typeof(VideoBloom));
        for (int i = 0; i < vbs.Length; i++)
        {
            VideoBloom vb = vbs[i] as VideoBloom;
            if (vb == null) continue;
            sb.Append("VideoBloom[").Append(i).Append("] en=").Append(vb.enabled)
              .Append(" Th=").Append(F(vb.Threshold))
              .Append(" Master=").Append(F(vb.MasterAmount))
              .Append(" Medium=").Append(F(vb.MediumAmount))
              .Append(" Large=").Append(F(vb.LargeAmount))
              .Append(" Kernel=").Append(F(vb.KernelSize))
              .Append(" tint=").Append(vb.Tint.r.ToString("F2", CultureInfo.InvariantCulture)).Append('/').Append(vb.Tint.g.ToString("F2", CultureInfo.InvariantCulture)).Append('/').Append(vb.Tint.b.ToString("F2", CultureInfo.InvariantCulture)).Append('/').Append(vb.Tint.a.ToString("F2", CultureInfo.InvariantCulture))
              .Append(" blendMode=").Append(vb.BlendMode.ToString())
              .Append('\n');
        }
        sb.Append("## ffxBloomPlus\n");
        UnityEngine.Object[] fbs = Resources.FindObjectsOfTypeAll(typeof(ffxBloomPlus));
        int fbCount = 0;
        for (int i = 0; i < fbs.Length; i++)
        {
            ffxBloomPlus fb2 = fbs[i] as ffxBloomPlus;
            if (fb2 == null) continue;
            fbCount++;
            if (fbCount <= 12)
            {
                sb.Append("ffxBloomPlus[").Append(i).Append("] en=").Append(fb2.enabled)
                  .Append(" enableBloom=").Append(fb2.enableBloom).Append(" th=").Append(F(fb2.threshold)).Append(" int=").Append(F(fb2.intensity))
                  .Append(" floor=").Append(-1).Append(" started=").Append(fb2.triggered).Append('\n');
            }
        }
        sb.Append("ffxBloomPlus total=").Append(fbCount).Append('\n');
        // 6.141：把每个滤镜组件的实际参数值打出来（只靠 enabled 无法复刻强度）
        sb.Append("## filterParams\n");
        // 6.352：TimeX 是各滤镜内部相位时钟（CameraFilterPack 的 *TimeX 字段），
        //   原实现里由脚本 OnRenderImage 里 TimeX += deltaTime 推进。
        //   这里单独打出来，用来定死「组件 enabled 期间累加」还是「全局时间」这一模型。
        sb.Append("## timex\n");
        foreach (KeyValuePair<Filter, MonoBehaviour> kv in v.filterToComp)
        {
            MonoBehaviour mbx = kv.Value;
            if (mbx == null) continue;
            Type tyx = mbx.GetType();
            FieldInfo fxa = tyx.GetField("TimeX", System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance);
            if (fxa == null) fxa = tyx.GetField("timeX", System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance);
            if (fxa == null) continue;
            string tx = "?";
            try { tx = F((float)fxa.GetValue(mbx)); } catch { tx = "err"; }
            sb.Append(kv.Key.ToString()).Append('\t').Append(tyx.Name)
              .Append(" en=").Append(mbx.enabled ? "1" : "0")
              .Append(" TimeX=").Append(tx).Append('\n');
        }
        foreach (KeyValuePair<Filter, MonoBehaviour> kv in v.filterToComp)
        {
            MonoBehaviour mb = kv.Value;
            if (mb == null) continue;
            Type ty = mb.GetType();
            sb.Append(kv.Key.ToString()).Append('\t').Append(ty.Name);
            FieldInfo[] fis = ty.GetFields(System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance);
            int printed = 0;
            for (int i = 0; i < fis.Length && printed < 14; i++)
            {
                if (fis[i].FieldType != typeof(float)) continue;
                string fn = fis[i].Name;
                if (fn == "TimeX" || fn == "timeX") continue;
                float val;
                try { val = (float)fis[i].GetValue(mb); } catch { continue; }
                sb.Append(' ').Append(fn).Append('=').Append(F(val));
                printed++;
            }
            // 材质上的着色器浮点参数（脚本里 SetFloat 的那些）
            Material mat = null;
            try
            {
                FieldInfo mf = ty.GetField("SCMaterial", System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance);
                if (mf != null) mat = mf.GetValue(mb) as Material;
            }
            catch { mat = null; }
            if (mat != null && mat.shader != null)
            {
                int pc = 0;
                try { pc = mat.shader.GetPropertyCount(); } catch { pc = 0; }
                int shown = 0;
                for (int i = 0; i < pc && shown < 10; i++)
                {
                    UnityEngine.Rendering.ShaderPropertyType pt;
                    try { pt = mat.shader.GetPropertyType(i); } catch { continue; }
                    if (pt != UnityEngine.Rendering.ShaderPropertyType.Float) continue;
                    string pn;
                    try { pn = mat.shader.GetPropertyName(i); } catch { continue; }
                    if (pn == "_TimeX") continue;
                    float pv;
                    try { pv = mat.GetFloat(pn); } catch { continue; }
                    sb.Append(" mat.").Append(pn).Append('=').Append(F(pv));
                    shown++;
                }
            }
            sb.Append('\n');
        }
        // 6.142：直接枚举材质，打出着色器上真正传进去的浮点值（脚本字段名不可靠）
        sb.Append("## mats\n");
        UnityEngine.Object[] mats = Resources.FindObjectsOfTypeAll(typeof(Material));
        for (int i = 0; i < mats.Length; i++)
        {
            Material mm = mats[i] as Material;
            if (mm == null || mm.shader == null) continue;
            string sname = mm.shader.name;
            if (sname.IndexOf("Grain", StringComparison.OrdinalIgnoreCase) < 0
                && sname.IndexOf("Glitch", StringComparison.OrdinalIgnoreCase) < 0
                && sname.IndexOf("Sharpen", StringComparison.OrdinalIgnoreCase) < 0
                && sname.IndexOf("Aberration", StringComparison.OrdinalIgnoreCase) < 0
                && sname.IndexOf("FishEye", StringComparison.OrdinalIgnoreCase) < 0
                && sname.IndexOf("Glow", StringComparison.OrdinalIgnoreCase) < 0
                && sname.IndexOf("Wave", StringComparison.OrdinalIgnoreCase) < 0
                && sname.IndexOf("Blur", StringComparison.OrdinalIgnoreCase) < 0
                // 6.355：把还缺真值的 7 支 legacy 组件的材质也纳入（Compression/LED/Neon/Rain/
                //   Blizzard/LightWater/Sharpn/Static(Noise_TV)），一次启动即可拿到振幅与时钟
                && sname.IndexOf("Compression", StringComparison.OrdinalIgnoreCase) < 0
                && sname.IndexOf("TV_LED", StringComparison.OrdinalIgnoreCase) < 0
                && sname.IndexOf("Neon", StringComparison.OrdinalIgnoreCase) < 0
                && sname.IndexOf("Rain", StringComparison.OrdinalIgnoreCase) < 0
                && sname.IndexOf("Blizzard", StringComparison.OrdinalIgnoreCase) < 0
                && sname.IndexOf("Light_Water", StringComparison.OrdinalIgnoreCase) < 0
                && sname.IndexOf("Noise_TV", StringComparison.OrdinalIgnoreCase) < 0
                // 6.424：Drawing_* 组的材质浮点（Toon 的 _Distortion/_DotSize、Lines 的 _Value/_Value2 等）
                && sname.IndexOf("Drawing_", StringComparison.OrdinalIgnoreCase) < 0) continue;
            sb.Append("mat ").Append(mm.name).Append(" shader=").Append(sname);
            int pc2 = 0;
            try { pc2 = mm.shader.GetPropertyCount(); } catch { pc2 = 0; }
            for (int j = 0; j < pc2; j++)
            {
                UnityEngine.Rendering.ShaderPropertyType pt2;
                try { pt2 = mm.shader.GetPropertyType(j); } catch { continue; }
                bool isScalar = pt2 == UnityEngine.Rendering.ShaderPropertyType.Float
                             || pt2 == UnityEngine.Rendering.ShaderPropertyType.Range;
                if (isScalar)
                {
                    string pn2;
                    try { pn2 = mm.shader.GetPropertyName(j); } catch { continue; }
                    float pv2;
                    try { pv2 = mm.GetFloat(pn2); } catch { continue; }
                    string tag2 = pt2 == UnityEngine.Rendering.ShaderPropertyType.Range ? "[R]" : "[F]";
                    sb.Append(' ').Append(pn2).Append(tag2).Append('=').Append(pv2.ToString("F4", CultureInfo.InvariantCulture));
                }
                else if (pt2 == UnityEngine.Rendering.ShaderPropertyType.Vector)
                {
                    string pn3;
                    try { pn3 = mm.shader.GetPropertyName(j); } catch { continue; }
                    Vector4 vv;
                    try { vv = mm.GetVector(pn3); } catch { continue; }
                    sb.Append(' ').Append(pn3).Append("=(").Append(vv.x.ToString("F4", CultureInfo.InvariantCulture))
                      .Append(',').Append(vv.y.ToString("F4", CultureInfo.InvariantCulture))
                      .Append(',').Append(vv.z.ToString("F4", CultureInfo.InvariantCulture))
                      .Append(',').Append(vv.w.ToString("F4", CultureInfo.InvariantCulture)).Append(')');
                }
            }
            sb.Append('\n');
            // 6.360：主贴图与常见第二贴图名 + UV 偏移/缩放（Rain/Blizzard 的 FX 贴图在运行时才绑定，
            //   若用 SetTextureOffset 做滚动，这里能直接看到 offset 随 t 变化）。
            try
            {
                Texture mt = mm.mainTexture;
                Vector2 mo = mm.mainTextureOffset, ms = mm.mainTextureScale;
                sb.Append("  mt=").Append(mt == null ? "null" : mt.name + " " + mt.width + "x" + mt.height)
                  .Append(" off=(").Append(mo.x.ToString("F5", CultureInfo.InvariantCulture)).Append(',')
                  .Append(mo.y.ToString("F5", CultureInfo.InvariantCulture)).Append(") scale=(")
                  .Append(ms.x.ToString("F5", CultureInfo.InvariantCulture)).Append(',')
                  .Append(ms.y.ToString("F5", CultureInfo.InvariantCulture)).Append(")\n");
            }
            catch (Exception e) { sb.Append("  mt?err:").Append(e.GetType().Name).Append('\n'); }
            string[] texCand = new string[] { "_MainTex2", "_MainTex3", "_Tex2", "_Texture2", "_Tex1", "_Mask" };
            for (int ti = 0; ti < texCand.Length; ti++)
            {
                Texture tx2 = null;
                try { tx2 = mm.GetTexture(texCand[ti]); } catch { tx2 = null; }
                if (tx2 == null) continue;
                Vector2 o2 = Vector2.zero;
                try { o2 = mm.GetTextureOffset(texCand[ti]); } catch { }
                sb.Append("  t2.").Append(texCand[ti]).Append('=').Append(tx2.name).Append(' ')
                  .Append(tx2.width).Append('x').Append(tx2.height)
                  .Append(" off=(").Append(o2.x.ToString("F5", CultureInfo.InvariantCulture)).Append(',')
                  .Append(o2.y.ToString("F5", CultureInfo.InvariantCulture)).Append(')');
                Texture2D t2d2 = tx2 as Texture2D;
                if (t2d2 != null && texDump && tx2.name.IndexOf("TempBuffer") < 0)
                {
                    try
                    {
                        Color32[] px2 = t2d2.GetPixels32();
                        byte[] b2 = new byte[px2.Length * 4];
                        for (int k2 = 0; k2 < px2.Length; k2++)
                        {
                            b2[k2 * 4 + 0] = px2[k2].r; b2[k2 * 4 + 1] = px2[k2].g;
                            b2[k2 * 4 + 2] = px2[k2].b; b2[k2 * 4 + 3] = px2[k2].a;
                        }
                        string tf2 = path + "_t2" + texCand[ti].TrimStart('_') + "_" + tx2.width + "x" + tx2.height + ".raw";
                        File.WriteAllBytes(tf2, b2);
                        sb.Append(" [raw+").Append(tf2.Substring(tf2.LastIndexOf('\\') + 1)).Append(']');
                    }
                    catch (Exception e) { sb.Append(" [rawfail:").Append(e.GetType().Name).Append(']'); }
                }
                sb.Append('\n');
            }
            for (int j = 0; j < pc2; j++)
            {
                UnityEngine.Rendering.ShaderPropertyType pt3;
                try { pt3 = mm.shader.GetPropertyType(j); } catch { continue; }
                if (pt3 != UnityEngine.Rendering.ShaderPropertyType.Texture) continue;
                string pn4;
                try { pn4 = mm.shader.GetPropertyName(j); } catch { continue; }
                Texture tx = null;
                try { tx = mm.GetTexture(pn4); } catch { tx = null; }
                if (tx == null) { sb.Append("  t.").Append(pn4).Append("=null"); continue; }
                sb.Append("  t.").Append(pn4).Append('=').Append(tx.name).Append(' ')
                  .Append(tx.width).Append('x').Append(tx.height);
                Texture2D t2d = tx as Texture2D;
                if (t2d != null && texDump && tx.name != "TempBuffer" && tx.name.IndexOf("PlaceHolder") < 0)
                {
                    try
                    {
                        Color32[] px = t2d.GetPixels32();
                        byte[] buf = new byte[px.Length * 4];
                        for (int k = 0; k < px.Length; k++)
                        {
                            buf[k * 4 + 0] = px[k].r; buf[k * 4 + 1] = px[k].g;
                            buf[k * 4 + 2] = px[k].b; buf[k * 4 + 3] = px[k].a;
                        }
                        string tf = path + "_" + pn4.TrimStart('_') + "_" + tx.width + "x" + tx.height + ".raw";
                        File.WriteAllBytes(tf, buf);
                        sb.Append(" [raw+").Append(tf.Substring(tf.LastIndexOf('\\') + 1)).Append(']');
                    }
                    catch (Exception e) { sb.Append(" [rawfail:").Append(e.GetType().Name).Append(']'); }
                }
            }
            sb.Append('\n');
            // 6.143：未在 Properties 里声明的 uniform 也要探（着色器里直接 CB 传的强度/时间）
            string[] cand = new string[] { "_TimeX", "_Value", "_Value2", "Value", "Value2", "_Intensity", "_Intensity2",
                "_GrainIntensity", "GrainIntensity", "_Speed", "_Amount", "_Offset", "_RedFade", "_MainTex_TexelSize", "_Value1", "_Value3", "_Value4", "_Value5", "_ScreenResolution", "FastFilter",
                // 6.355：7 支 legacy 组件的真实 uniform（属性名不在 Properties 里，只能这样探）
                "_Parasite", "_Size", "_Distortion", "_DotSize", "_DotSize2", "_EdgeWeight", "_Circle", "_Eyes", "_CenterX", "_CenterY",
                "_BlurDirection", "_Fade", "_StormFlashOnOff", "_Bias", "_Fade_With_Original", "_Threshold", "_Value6", "_Value7" };
            for (int ci2 = 0; ci2 < cand.Length; ci2++)
            {
                float cv = 0f;
                try { cv = mm.GetFloat(cand[ci2]); } catch { cv = 0f; }
                if (Math.Abs(cv) > 1e-9f) sb.Append("  u.").Append(cand[ci2]).Append('=').Append(cv.ToString("F4", CultureInfo.InvariantCulture));
            }
        }
        Camera[] cams = Camera.allCameras;
        for (int i = 0; i < cams.Length; i++)
        {
            Camera c = cams[i];
            if (c == null) continue;
            Vector3 p = c.transform.position;
            sb.Append(i).Append('\t').Append(c.name).Append("\ten=").Append(c.enabled).Append("\tdepth=").Append(F(c.depth))
              .Append("\tpx=").Append(c.pixelWidth).Append('x').Append(c.pixelHeight)
              .Append("\tortho=").Append(c.orthographic ? "1" : "0").Append("\tsize=").Append(F(c.orthographicSize))
              .Append("\tpos=").Append(F(p.x)).Append(',').Append(F(p.y)).Append(',').Append(F(p.z))
              .Append("\trotZ=").Append(F(c.transform.eulerAngles.z))
              .Append('\n');
        }
        File.WriteAllText(path, sb.ToString());
        Log("dumped filters+cams -> " + path);
    }

    void DumpCamera(string path, double t)
    {
        Camera cam = PickCam();
        StringBuilder sb = new StringBuilder();
        sb.Append("# song_t=").Append(F(t)).Append('\n');
        if (cam == null) { sb.Append("# no main camera\n"); File.WriteAllText(path, sb.ToString()); return; }
        Vector3 p = cam.transform.position;
        sb.Append("pos=").Append(F(p.x)).Append(',').Append(F(p.y)).Append(',').Append(F(p.z)).Append('\n');
        sb.Append("ortho=").Append(cam.orthographic ? "1" : "0").Append(" size=").Append(F(cam.orthographicSize)).Append('\n');
        sb.Append("rotZ=").Append(F(cam.transform.eulerAngles.z)).Append('\n');
        // 6.338：相机跟随目标真值。原版 UpdateFollowCam 的 topos 是
        // furthestPlanet.transform.position，不是砖心；t52 的 20px 偏差必须用这颗行星的实际位置判定。
        try
        {
            scrPlanet cp = (scrController.instance != null) ? scrController.instance.chosenPlanet : null;
            if (cp != null)
            {
                Vector3 pp = cp.transform.position;
                float spd = -1f;
                try { if (cp.planetarySystem != null) spd = (float)cp.planetarySystem.speed; } catch { }
                int fl = -1;
                try { if (cp.currfloor != null) fl = cp.currfloor.seqID; } catch { }
                sb.Append("PLANET chosen pos=").Append(F(pp.x)).Append(',').Append(F(pp.y))
                  .Append(" floor=").Append(fl).Append(" speed=").Append(F(spd)).Append('\n');
            }
        }
        catch (Exception) { }
        sb.Append("pixelRect=").Append(cam.pixelWidth).Append('x').Append(cam.pixelHeight).Append('\n');
        sb.Append("clearFlags=").Append(cam.clearFlags.ToString()).Append(" bgColor=")
          .Append(F(cam.backgroundColor.r)).Append(',').Append(F(cam.backgroundColor.g)).Append(',')
          .Append(F(cam.backgroundColor.b)).Append(',').Append(F(cam.backgroundColor.a)).Append('\n');
        // 全屏 UI Image 的底色（背景/Flash/ScreenTile 之类往往走 Canvas，不在 SpriteRenderer 列表里）
        UnityEngine.UI.Image[] imgs = Resources.FindObjectsOfTypeAll<UnityEngine.UI.Image>();
        for (int i = 0; i < imgs.Length; i++)
        {
            UnityEngine.UI.Image im = imgs[i];
            if (im == null || im.gameObject == null || !im.gameObject.activeInHierarchy) continue;
            Color c = im.color;
            if (c.a <= 0.01f) continue;
            Vector2 sz = im.rectTransform.rect.size;
            if (sz.x * sz.y < 100f) continue;
            sb.Append("IMG ").Append(im.gameObject.name).Append(" parent=")
              .Append(im.transform.parent != null ? im.transform.parent.name : "-")
              .Append(" color=").Append(F(c.r)).Append(',').Append(F(c.g)).Append(',').Append(F(c.b)).Append(',').Append(F(c.a))
              .Append(" size=").Append(F(sz.x)).Append('x').Append(F(sz.y)).Append('\n');
        }
        // 6.334：背景真值 —— 原版把背景拆成 BGStaticCam / BGMovingCam 两层再交给主相机合成，
        // 只看主相机截图无法判断当前 custBG 用的是哪张图、什么颜色、是否 Tiled/Loop。
        Camera[] allbg = Camera.allCameras;
        for (int i = 0; i < allbg.Length; i++)
        {
            Camera bc = allbg[i];
            if (bc == null) continue;
            Vector3 bp = bc.transform.position;
            Vector3 br = bc.transform.eulerAngles;
            sb.Append("BGCAM ").Append(bc.name).Append(" en=").Append(bc.enabled)
              .Append(" depth=").Append(F(bc.depth))
              .Append(" pos=").Append(F(bp.x)).Append(',').Append(F(bp.y)).Append(',').Append(F(bp.z))
              .Append(" rot=").Append(F(br.x)).Append(',').Append(F(br.y)).Append(',').Append(F(br.z))
              .Append(" size=").Append(F(bc.orthographicSize))
              .Append(" clear=").Append(bc.clearFlags)
              .Append(" bg=").Append(F(bc.backgroundColor.r)).Append(',').Append(F(bc.backgroundColor.g))
              .Append(',').Append(F(bc.backgroundColor.b)).Append(',').Append(F(bc.backgroundColor.a))
              .Append(" mask=").Append(bc.cullingMask)
              .Append(" rt=").Append(bc.targetTexture == null ? "-" : bc.targetTexture.width + "x" + bc.targetTexture.height)
              .Append('\n');
        }
        UnityEngine.Object[] custs = Resources.FindObjectsOfTypeAll(typeof(scrCustomBackgroundSprite));
        for (int i = 0; i < custs.Length; i++)
        {
            scrCustomBackgroundSprite cb = custs[i] as scrCustomBackgroundSprite;
            if (cb == null || cb.displayedSprite == null) continue;
            SpriteRenderer sr = cb.displayedSprite;
            Sprite sp = sr.sprite;
            Texture tx = sp != null ? sp.texture : null;
            Color col = sr.color;
            Vector3 cp = cb.transform.position;
            Vector3 cr = cb.transform.eulerAngles;
            Vector3 cs = cb.transform.localScale;
            sb.Append("CUSTBG go=").Append(cb.gameObject.name)
              .Append(" active=").Append(cb.gameObject.activeInHierarchy)
              .Append(" layer=").Append(cb.gameObject.layer)
              .Append(" tex=").Append(tx != null ? tx.name : "-")
              .Append(" texSize=").Append(tx != null ? tx.width + "x" + tx.height : "-")
              .Append(" sprite=").Append(sp != null ? sp.name : "-")
              .Append(" color=").Append(F(col.r)).Append(',').Append(F(col.g)).Append(',').Append(F(col.b)).Append(',').Append(F(col.a))
              .Append(" size=").Append(F(sr.size.x)).Append('x').Append(F(sr.size.y))
              .Append(" drawMode=").Append(sr.drawMode)
              .Append(" order=").Append(sr.sortingOrder)
              .Append(" sh=").Append(sr.sharedMaterial != null && sr.sharedMaterial.shader != null ? sr.sharedMaterial.shader.name : "-")
              .Append(" fit=").Append(cb.fitScreen).Append(" tiled=").Append(cb.tiled)
              .Append(" loop=").Append(cb.looping).Append(" lockRot=").Append(cb.lockRot)
              .Append(" imgSize=").Append(F(cb.imgSize.x)).Append('x').Append(F(cb.imgSize.y))
              .Append(" pos=").Append(F(cp.x)).Append(',').Append(F(cp.y)).Append(',').Append(F(cp.z))
              .Append(" rot=").Append(F(cr.x)).Append(',').Append(F(cr.y)).Append(',').Append(F(cr.z))
              .Append(" scale=").Append(F(cs.x)).Append(',').Append(F(cs.y))
              .Append(" par=").Append(F(cb.parallax != null ? cb.parallax.multiplier_x : 0f))
              .Append(',').Append(F(cb.parallax != null ? cb.parallax.multiplier_y : 0f))
              .Append('\n');
        }
        File.WriteAllText(path, sb.ToString());
    }

    // 装饰渲染真值：shader 名、混合模式、tile/repeat、opacity、smoothing
    string DecoExtra(scrVisualDecoration v, SpriteRenderer sr)
    {
        StringBuilder b = new StringBuilder();
        try
        {
            Material m = sr != null ? sr.sharedMaterial : null;
            string sh = (m != null && m.shader != null) ? m.shader.name : "-";
            b.Append("\tsh=").Append(sh);
        }
        catch (Exception) { b.Append("\tsh=?"); }
        try
        {
            var f = typeof(scrVisualDecoration).GetField("blendMode",
                System.Reflection.BindingFlags.Instance | System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.NonPublic);
            b.Append("\tblm=").Append(f != null ? f.GetValue(v).ToString() : "-");
        }
        catch (Exception) { b.Append("\tblm=?"); }
        try
        {
            var f = typeof(scrVisualDecoration).GetField("repeatX",
                System.Reflection.BindingFlags.Instance | System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.NonPublic);
            var g = typeof(scrVisualDecoration).GetField("repeatY",
                System.Reflection.BindingFlags.Instance | System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.NonPublic);
            b.Append("\trep=").Append(f != null ? F(Convert.ToDouble(f.GetValue(v))) : "-")
             .Append(',').Append(g != null ? F(Convert.ToDouble(g.GetValue(v))) : "-");
        }
        catch (Exception) { b.Append("\trep=?"); }
        try
        {
            Material m = sr != null ? sr.sharedMaterial : null;
            if (m != null && m.HasProperty("_Tile"))
            {
                Vector4 tv = m.GetVector("_Tile");
                b.Append("\ttilev=").Append(F(tv.x)).Append(',').Append(F(tv.y));
            }
            if (m != null && m.HasProperty("_Opacity"))
                b.Append("\top=").Append(F(m.GetFloat("_Opacity")));
            if (m != null && m.HasProperty("_Color"))
            {
                Color mc = m.GetColor("_Color");
                b.Append("\tmc=").Append(F(mc.r)).Append('/').Append(F(mc.g)).Append('/').Append(F(mc.b)).Append('/').Append(F(mc.a));
            }
            if (m != null && m.shader != null)
            {
                // 贴图的 mip/过滤：Unity 里 material.mainTexture 的 filterMode 决定是否三线性
                Texture t = m.mainTexture;
                if (t != null)
                    b.Append("\tfilt=").Append(t.filterMode.ToString()).Append("/").Append(t.mipmapCount.ToString());
            }
        }
        catch (Exception) { b.Append("\tpropx=?"); }
        return b.ToString();
    }

    // dumpbg：把 BGStaticCam / BGMovingCam 上挂的 SpriteRenderer 全列出来（名字/贴图/颜色/缩放/世界坐标），
    //   并把贴图存到 outdir 里。用来查"默认背景到底画的是什么贴图"。
    // dumpfloor：把镜头附近那块砖的全部子 SpriteRenderer（topGlow/bottomGlow/…）连贴图存下来，
    //   用来核对砖发光 sprite 的真实贴图、尺寸与颜色。
    void DumpFloor(string path)
    {
        StringBuilder sb = new StringBuilder();
        scrLevelMaker lm = scrLevelMaker.instance;
        if (lm == null || lm.listFloors == null || lm.listFloors.Count == 0) { File.WriteAllText(path, "# no floors\n"); return; }
        Camera cam = PickCam();
        Vector3 cp = (cam != null) ? cam.transform.position : Vector3.zero;
        int best = 0; float bd = float.MaxValue;
        for (int i = 0; i < lm.listFloors.Count; i++)
        {
            var f0 = lm.listFloors[i];
            if (f0 == null) continue;
            float d0 = (f0.transform.position - cp).sqrMagnitude;
            if (d0 < bd) { bd = d0; best = i; }
        }
        int n = 0;
        for (int k = 0; k < lm.listFloors.Count; k++)
        {
            var fl = lm.listFloors[k];
            if (fl == null) continue;
            sb.Append("# FLOOR idx=").Append(k).Append(" pos=").Append(F(fl.transform.position.x)).Append(',').Append(F(fl.transform.position.y))
              .Append(" scale=").Append(F(fl.transform.localScale.x)).Append(',').Append(F(fl.transform.localScale.y)).Append('\n');
            try
            {
                var pr0 = fl.floorRenderer != null ? fl.floorRenderer.renderer : null;
                if (pr0 != null) sb.Append("# parent order=").Append(pr0.sortingOrder).Append(" layer=").Append(pr0.sortingLayerName).Append('\n');
            }
            catch { }
            foreach (Transform ch in fl.transform)
            {
                if (ch == null) continue;
                SpriteRenderer sr = ch.GetComponent<SpriteRenderer>();
                if (sr == null) continue;
                Sprite sp = sr.sprite;
                Vector3 ls = sr.transform.lossyScale;
                Material sm = sr.sharedMaterial;
                sb.Append("SR\t").Append(ch.name).Append('\t')
                  .Append(sp != null ? sp.name : "-").Append('\t')
                  .Append(sp != null && sp.texture != null ? (sp.texture.name + " " + sp.texture.width + "x" + sp.texture.height + " ppu=" + F(sp.pixelsPerUnit)) : "-").Append('\t')
                  .Append("rect=").Append(sp != null ? F(sp.rect.x) + "," + F(sp.rect.y) + "," + F(sp.rect.width) + "," + F(sp.rect.height) : "-").Append('\t')
                  .Append(sr.enabled ? "en=1" : "en=0").Append('\t')
                  .Append("actSelf=").Append(sr.gameObject.activeSelf ? "1" : "0").Append('\t')
                  .Append("actHier=").Append(sr.gameObject.activeInHierarchy ? "1" : "0").Append('\t')
                  .Append("col=").Append(F(sr.color.r)).Append('/').Append(F(sr.color.g)).Append('/').Append(F(sr.color.b)).Append('/').Append(F(sr.color.a)).Append('\t')
                  .Append("lossy=").Append(F(ls.x)).Append(',').Append(F(ls.y)).Append('\t')
                  .Append("bounds=").Append(F(sr.bounds.size.x)).Append('x').Append(F(sr.bounds.size.y)).Append('\t')
                  .Append("localPos=").Append(F(sr.transform.localPosition.x)).Append(',').Append(F(sr.transform.localPosition.y)).Append('\t')
                  .Append("worldPos=").Append(F(sr.transform.position.x)).Append(',').Append(F(sr.transform.position.y)).Append(',').Append(F(sr.transform.position.z)).Append('\t')
                  .Append("mat=").Append(sm != null ? sm.name : "-").Append('\t')
                  .Append("shader=").Append(sm != null && sm.shader != null ? sm.shader.name : "-").Append('\t')
                  .Append("blend=").Append(BlendStr(sm)).Append('\t')
                  .Append("matcol=").Append(MaterialColorStr(sm)).Append('\t')
                  .Append("layer=").Append(sr.sortingLayerName).Append(" order=").Append(sr.sortingOrder).Append('\n');
                if (sp != null && sp.texture != null)
                {
                    try
                    {
                        SaveTexRegion(sp.texture, sp.rect, Path.Combine(outdir, "floortex_" + n + "_" + ch.name + ".png"));
                        n++;
                    }
                    catch (Exception e) { sb.Append("# save fail ").Append(e.Message).Append('\n'); }
                }
            }
        }
        sb.Append("# saved_tex=").Append(n).Append('\n');
        File.WriteAllText(path, sb.ToString());
    }

    void DumpBg(string path)
    {
        StringBuilder sb = new StringBuilder();
        sb.Append("# BGDUMP\n");
        int n = 0;
        foreach (Camera c in Camera.allCameras)
        {
            if (c == null) continue;
            sb.Append("# CAM ").Append(c.name).Append(" ortho=").Append(c.orthographic ? "1" : "0")
              .Append(" size=").Append(F(c.orthographicSize))
              .Append(" depth=").Append(F(c.depth))
              .Append(" culling=").Append(c.cullingMask.ToString()).Append('\n');
            SpriteRenderer[] srs = c.GetComponentsInChildren<SpriteRenderer>(true);
            foreach (SpriteRenderer sr in srs)            {
                if (sr == null) continue;
                Sprite sp = sr.sprite;
                Vector3 ls = sr.transform.lossyScale;
                sb.Append("SR\t").Append(c.name).Append('\t').Append(sr.name).Append('\t')
                  .Append(sp != null ? sp.name : "-").Append('\t')
                  .Append(sp != null && sp.texture != null ? (sp.texture.name + " " + sp.texture.width + "x" + sp.texture.height) : "-").Append('\t')
                  .Append(sr.enabled ? "en=1" : "en=0").Append('\t')
                  .Append("col=").Append(F(sr.color.r)).Append('/').Append(F(sr.color.g)).Append('/').Append(F(sr.color.b)).Append('/').Append(F(sr.color.a)).Append('\t')
                  .Append("scale=").Append(F(ls.x)).Append(',').Append(F(ls.y)).Append('\t')
                  .Append("pos=").Append(F(sr.transform.position.x)).Append(',').Append(F(sr.transform.position.y)).Append(',').Append(F(sr.transform.position.z)).Append('\t')
                  .Append("order=").Append(sr.sortingOrder).Append('\t')
                  .Append("mat=").Append(sr.sharedMaterial != null ? sr.sharedMaterial.name : "-").Append('\t')
                  .Append("mt=").Append(sr.sharedMaterial != null && sr.sharedMaterial.mainTexture != null
                        ? (sr.sharedMaterial.mainTexture.name + " " + sr.sharedMaterial.mainTexture.width + "x" + sr.sharedMaterial.mainTexture.height) : "-")
                  .Append('\n');
                if (sr.sharedMaterial != null && sr.sharedMaterial.mainTexture != null)
                {
                    try
                    {
                        Texture mt0 = sr.sharedMaterial.mainTexture;
                        SaveTexRegion(mt0, new Rect(0, 0, mt0.width, mt0.height),
                                      Path.Combine(outdir, "mattex_" + n + "_" + sr.name + ".png"));
                        n++;
                    }
                    catch (Exception e0) { sb.Append("# save mat fail ").Append(e0.Message).Append('\n'); }
                }
                if (sp != null && sp.texture != null)
                {
                    try
                    {
                        string nm = sp.name.Replace('/', '_').Replace('\\', '_');
                        SaveTexRegion(sp.texture, sp.rect, Path.Combine(outdir, "bgtex_" + n + "_" + nm + ".png"));
                        n++;
                    }
                    catch (Exception e) { sb.Append("# save fail ").Append(e.Message).Append('\n'); }
                }
            }
            // 全类型 Renderer：抓 MeshRenderer / 其它带材质的对象（默认背景 "lofi-bg" 常常是这一类）
            Renderer[] rrs = c.GetComponentsInChildren<Renderer>(true);
            foreach (Renderer rr in rrs)
            {
                if (rr == null || rr is SpriteRenderer) continue;
                Material mt = rr.sharedMaterial;
                Texture tex = (mt != null && mt.HasProperty("_MainTex")) ? mt.mainTexture : null;
                sb.Append("RD\t").Append(c.name).Append('\t').Append(rr.name).Append('\t')
                  .Append(rr.GetType().Name).Append('\t')
                  .Append(mt != null ? mt.name : "-").Append('\t')
                  .Append(mt != null && mt.shader != null ? mt.shader.name : "-").Append('\t')
                  .Append(tex != null ? (tex.name + " " + tex.width + "x" + tex.height) : "-").Append('\t')
                  .Append(rr.enabled ? "en=1" : "en=0").Append('\t')
                  .Append("scale=").Append(F(rr.transform.lossyScale.x)).Append(',').Append(F(rr.transform.lossyScale.y)).Append('\t')
                  .Append("pos=").Append(F(rr.transform.position.x)).Append(',').Append(F(rr.transform.position.y)).Append(',').Append(F(rr.transform.position.z)).Append('\n');
                if (tex != null)
                {
                    try
                    {
                        string nm2 = tex.name.Replace('/', '_');
                        SaveTexRegion(tex, new Rect(0, 0, tex.width, tex.height), Path.Combine(outdir, "rdtex_" + n + "_" + nm2 + ".png"));
                        n++;
                    }
                    catch (Exception e2) { sb.Append("# save fail ").Append(e2.Message).Append('\n'); }
                }
            }
        }
        sb.Append("# saved_tex=").Append(n).Append('\n');
        File.WriteAllText(path, sb.ToString());
    }

    void DumpDecos(string path, double t)
    {
        scrDecorationManager dm = scrDecorationManager.instance;
        Camera cam = PickCam();
        StringBuilder sb = new StringBuilder();
        sb.Append("# song_t=").Append(F(t)).Append("  screen=").Append(Screen.width).Append("x").Append(Screen.height).Append('\n');
        if (dm == null || dm.allDecorations == null) { sb.Append("# no deco manager\n"); File.WriteAllText(path, sb.ToString()); return; }
        sb.Append("# idx\ttag\tsprite\tspriteGeom\tenabled\topacity\tcolorRGBA\tsortLayer\tsortOrder\tworldXY\tworldScaleXY\tscreenRectLBRT\tisVisible\n");
        if (cam != null)
        {
            sb.Append("# cam orthoSize=").Append(F(cam.orthographicSize)).Append(" pxPerUnit=").Append(F((double)Screen.height / (2.0 * cam.orthographicSize))).Append(" name=").Append(cam.name).Append('\n');
        }
        foreach (Camera c in Camera.allCameras)
        {
            sb.Append("# CAM name=").Append(c.name).Append(" ortho=").Append(c.orthographic ? "1" : "0")
              .Append(" size=").Append(F(c.orthographicSize))
              .Append(" pxPerUnit=").Append(F((double)Screen.height / (2.0 * c.orthographicSize)))
              .Append(" pos=").Append(F(c.transform.position.x)).Append(',').Append(F(c.transform.position.y)).Append(',').Append(F(c.transform.position.z))
              .Append(" depth=").Append(F(c.depth)).Append(" culling=").Append(c.cullingMask.ToString()).Append('\n');
        }
        // 砖间距真值：tileSize 与相邻砖的世界/屏幕距离，用来定"每砖多少像素"
        try
        {
            var lm = scrLevelMaker.instance;
            if (lm != null && lm.listFloors != null && lm.listFloors.Count > 3)
            {
                sb.Append("# TILE tileSize=").Append(F(ADOBase.controller.tileSize))
                  .Append(" nFloors=").Append(lm.listFloors.Count).Append('\n');
                int n0 = Math.Min(lm.listFloors.Count - 3, Math.Max(0, (int)(t * 100) % 200));
                for (int k = n0; k < n0 + 3; k++)
                {
                    Vector3 a = lm.listFloors[k].transform.position;
                    Vector3 b = lm.listFloors[k + 1].transform.position;
                    float dw = Vector2.Distance(new Vector2(a.x, a.y), new Vector2(b.x, b.y));
                    string s2 = "";
                    if (cam != null)
                    {
                        Vector3 sa = cam.WorldToScreenPoint(a);
                        Vector3 sb2 = cam.WorldToScreenPoint(b);
                        s2 = " screenDist=" + F(Vector2.Distance(new Vector2(sa.x, sa.y), new Vector2(sb2.x, sb2.y)))
                           + " screenA=" + F(sa.x) + "," + F(sa.y);
                    }
                    sb.Append("# TILE f").Append(k).Append(" world=").Append(F(a.x)).Append(',').Append(F(a.y))
                      .Append(" worldDist=").Append(F(dw)).Append(s2).Append('\n');
                }
            }
        }
        catch (Exception e) { sb.Append("# TILE fail ").Append(e.Message).Append('\n'); }
        for (int i = 0; i < dm.allDecorations.Count; i++)
        {
            scrVisualDecoration v = dm.allDecorations[i] as scrVisualDecoration;
            if (v == null)
            {
                // 6.489：AddObject 对象装饰不是 scrVisualDecoration，没有 SpriteRenderer，
                //        旧代码直接打 "?" 丢了全部信息。这里按类型单独导出。
                scrObjectDecoration od = dm.allDecorations[i] as scrObjectDecoration;
                if (od == null) { sb.Append(i).Append("\t?\n"); continue; }
                Vector3 ow = od.transform.position;
                sb.Append("# OBJ idx=").Append(i).Append(" type=").Append(od.objectType.ToString())
                  .Append(" world=").Append(F(ow.x)).Append(',').Append(F(ow.y))
                  .Append(" lsc=").Append(F(od.transform.localScale.x)).Append(',').Append(F(od.transform.localScale.y))
                  .Append(" rot=").Append(F(od.transform.eulerAngles.z)).Append('\n');
                Transform[] chs = od.transform.GetComponentsInChildren<Transform>(true);
                for (int ci = 0; ci < chs.Length; ci++)
                {
                    Transform ch = chs[ci];
                    SpriteRenderer sr2 = ch.GetComponent<SpriteRenderer>();
                    sb.Append("#   CH ").Append(ch.name)
                      .Append(" act=").Append(ch.gameObject.activeInHierarchy ? "1" : "0")
                      .Append(" lpos=").Append(F(ch.localPosition.x)).Append(',').Append(F(ch.localPosition.y))
                      .Append(" wpos=").Append(F(ch.position.x)).Append(',').Append(F(ch.position.y))
                      .Append(" lsc=").Append(F(ch.localScale.x)).Append(',').Append(F(ch.localScale.y))
                      .Append(" spr=").Append((sr2 != null && sr2.sprite != null) ? sr2.sprite.name : "-")
                      .Append(" col=").Append(sr2 != null ? (F(sr2.color.r) + "/" + F(sr2.color.g) + "/" + F(sr2.color.b) + "/" + F(sr2.color.a)) : "-")
                      .Append(" so=").Append(sr2 != null ? sr2.sortingOrder.ToString() : "-")
                      .Append('\n');
                }
                continue;
            }
            SpriteRenderer sr = v.spriteRenderer;
            string sp = (sr != null && sr.sprite != null) ? ((sr.sprite.texture != null) ? sr.sprite.texture.name : sr.sprite.name) : "-";
            Vector3 wp = sr != null ? sr.transform.position : Vector3.zero;
            Vector3 ws = sr != null ? sr.transform.lossyScale : Vector3.zero;
            string rect = "-";
            string geom = "-";
            bool vis = false;
            if (sr != null && sr.sprite != null)
            {
                Sprite sp0 = sr.sprite;
                geom = F((double)sp0.pixelsPerUnit) + "|" + F(sp0.rect.width) + "x" + F(sp0.rect.height) + "|" +
                       F(sr.bounds.size.x) + "x" + F(sr.bounds.size.y) + "|" +
                       "piv" + F(sp0.pivot.x) + "," + F(sp0.pivot.y) +
                       // 台账 6.459/6.460：区分「运行时贴图被改成 2628」/「ppu 被改」/「tiled mesh 按整张纹理铺」
                       "|tw" + (sp0.texture != null ? (sp0.texture.width + "x" + sp0.texture.height) : "-") +
                       "|dr" + sr.drawMode.ToString() +
                       "|sz" + F(sr.size.x) + "x" + F(sr.size.y) +
                       "|sprb" + F(sp0.bounds.size.x) + "x" + F(sp0.bounds.size.y) +
                       "|lsc" + F(sr.transform.lossyScale.x) + "x" + F(sr.transform.lossyScale.y) +
                       // 台账 6.463：rainbow 的尺寸已对上但亮弧落点不同，必须比**朝向**。
                       // scrDecoration 的旋转写在 pivotTrans 上，所以同时打世界 Z、自身 local Z、父节点 local Z。
                       "|rot" + F(sr.transform.rotation.eulerAngles.z) +
                       "/" + F(sr.transform.localRotation.eulerAngles.z) +
                       "/" + F(sr.transform.parent != null ? sr.transform.parent.localRotation.eulerAngles.z : -999f);
            }
            if (sr != null && cam != null)
            {
                Bounds b = sr.bounds;
                Vector3 p0 = cam.WorldToScreenPoint(new Vector3(b.min.x, b.min.y, wp.z));
                Vector3 p1 = cam.WorldToScreenPoint(new Vector3(b.max.x, b.max.y, wp.z));
                rect = F(Mathf.Min(p0.x, p1.x)) + "," + F(Mathf.Min(p0.y, p1.y)) + "," + F(Mathf.Max(p0.x, p1.x)) + "," + F(Mathf.Max(p0.y, p1.y));
                vis = sr.isVisible;
            }
            sb.Append(i).Append('\t')
              .Append(v.decorationTag == null ? "-" : v.decorationTag).Append('\t')
              .Append(sp).Append('\t')
              .Append(geom).Append('\t')
              .Append(sr != null ? (sr.enabled ? "1" : "0") : "-").Append('\t')
              .Append(F(v.opacity)).Append('\t')
              .Append(F(v.color.r)).Append('/').Append(F(v.color.g)).Append('/').Append(F(v.color.b)).Append('/').Append(F(v.color.a)).Append('\t')
              .Append(sr != null ? sr.sortingLayerName : "-").Append('\t')
              .Append(sr != null ? sr.sortingOrder.ToString() : "-").Append('\t')
              .Append(F(wp.x)).Append(',').Append(F(wp.y)).Append('\t')
              .Append(F(ws.x)).Append(',').Append(F(ws.y)).Append('\t')
              .Append(rect).Append('\t')
              .Append(vis ? "1" : "0")
              // 追加：渲染器真实颜色 alpha / 激活态 / 渲染器 sortingOrder / bounds 四至
              .Append("\tsrA=").Append(sr != null ? F(sr.color.a) : "-")
              .Append("\tact=").Append(sr != null && sr.gameObject != null ? (sr.gameObject.activeInHierarchy ? "1" : "0") : "-")
              .Append("\tsrSO=").Append(sr != null ? sr.sortingOrder.ToString() : "-")
              .Append("\tmat=").Append(sr != null && sr.sharedMaterial != null ? sr.sharedMaterial.name : "-")
              // 追加：shader 名 / 混合模式 / tile 真值（装饰 tileShader 的 RepeatX/RepeatY 与 _Tile 向量）
              .Append(DecoExtra(v, sr))
              .Append('\n');
        }
        // RawImage：原版背景/视频往往挂在 Canvas 的 RawImage 上，Texture 可能是 RT
        UnityEngine.UI.RawImage[] raws = Resources.FindObjectsOfTypeAll<UnityEngine.UI.RawImage>();
        for (int i = 0; i < raws.Length; i++)
        {
            UnityEngine.UI.RawImage ri = raws[i];
            if (ri == null || ri.gameObject == null) continue;
            Color c = ri.color;
            Vector2 sz = ri.rectTransform.rect.size;
            if (sz.x * sz.y < 100f) continue;
            sb.Append("RAW ").Append(ri.gameObject.name)
              .Append(" parent=").Append(ri.transform.parent != null ? ri.transform.parent.name : "-")
              .Append(" active=").Append(ri.gameObject.activeInHierarchy ? "1" : "0")
              .Append(" tex=").Append(ri.texture != null ? ri.texture.name : "-")
              .Append(" isRT=").Append(ri.texture is RenderTexture ? "1" : "0")
              .Append(" color=").Append(F(c.r)).Append(',').Append(F(c.g)).Append(',').Append(F(c.b)).Append(',').Append(F(c.a))
              .Append(" size=").Append(F(sz.x)).Append('x').Append(F(sz.y)).Append('\n');
        }
        File.WriteAllText(path, sb.ToString());
        Log("dumped " + dm.allDecorations.Count + " decos -> " + path);

        // 统计"真正激活"的装饰：按 sprite 名分组，用于和我方 draw 次数对齐（查重复绘制）
        try
        {
            var tally = new System.Collections.Generic.Dictionary<string, int>();
            var tallyAlpha = new System.Collections.Generic.Dictionary<string, double>();
            var tallyVisible = new System.Collections.Generic.Dictionary<string, int>();
            for (int i = 0; i < dm.allDecorations.Count; i++)
            {
                scrVisualDecoration v = dm.allDecorations[i] as scrVisualDecoration;
                if (v == null) continue;
                SpriteRenderer sr = v.spriteRenderer;
                if (sr == null || sr.sprite == null) continue;
                if (!sr.enabled || !sr.gameObject.activeInHierarchy) continue;
                Color c = v.color;
                double eff = c.a * (v.opacity / 100.0);
                if (eff <= 0.005) continue;
                string key = (sr.sprite.texture != null) ? sr.sprite.texture.name : sr.sprite.name;
                if (!tally.ContainsKey(key)) { tally[key] = 0; tallyAlpha[key] = 0; }
                tally[key] = tally[key] + 1;
                tallyAlpha[key] = tallyAlpha[key] + eff;
                if (!tallyVisible.ContainsKey(key)) tallyVisible[key] = 0;
                if (sr.isVisible) tallyVisible[key] = tallyVisible[key] + 1;
            }
            StringBuilder tb = new StringBuilder();
            tb.Append("# ACTIVE (song_t=").Append(F(t)).Append(")\n");
            foreach (var kv in tally) tb.Append("# ACTIVE\t").Append(kv.Key).Append('\t').Append(kv.Value).Append("\tvis=").Append(tallyVisible[kv.Key]).Append("\tsumAlpha=").Append(F(tallyAlpha[kv.Key])).Append('\n');
            File.AppendAllText(path, tb.ToString());
            Log("active decos: " + tally.Count + " distinct sprites, " + " -> " + path);
        }
        catch (Exception e) { Log("active tally fail: " + e.Message); }
    }
}

// ===== 6.152 真渲染（帧步进）=====
// 思路：ADOFAI 的曲内时钟是 scrConductor.Update 里算的
//   songposition_minusi = (AudioSettings.dspTime - dspTimeSong - calibration_i) * song.pitch - addoffset
// （scrConductor.cs:876）。每帧在它之前把 dspTimeSong 反解成「让 songposition == 帧号/fps」的值，
// 再设 Time.captureFramerate = fps（Unity 官方离线渲染开关：每渲染一帧只推进 1/fps，不等垂直同步），
// 画面就与帧号严格对应，不受实时卡顿影响 —— 这正是 AETC(ADOFAI.EditorTweaks.ChartRendering) 的做法。
[DefaultExecutionOrder(-30000)]
public class FrameDriver : MonoBehaviour
{
    public int fps = 60;
    public double from = 0.0, to = 0.0;
    public string dir;
    public double coarse = 0.1;   // 追赶段步长（秒）：远处用粗步长快速推，进入窗口前 0.6 s 切回 1/fps
    public bool useCheckpoint = true;
    public bool doExit = true;
    public int reqW = 1920, reqH = 1080;   // 渲染分辨率：必须显式钉死，否则会沿用上一次残留的小窗（曾出过 640x360）
    // 常驻模式：不退出进程，一个窗口渲染完就冻结时钟等下一行请求，省掉每次 ~30 s 的载谱开销
    public bool serve = false;
    public string reqFile = "";
    // 批量清单模式（推荐）：一次启动按清单顺序连续渲染多个窗口，中途绝不暂停，状态与「一次跑到底」等价
    public string listFile = "";
    // 6.275：常驻模式下的随机跳转 + 预热
    public double pre = 1.0;        // 先渲染 from-pre 秒（不落帧），到 from 才开始落帧，用来冲掉 seek 重启的 tween
    public string tcp = "";         // 控制通道地址（由 ProbeServer 监听）
    double capFrom = -1.0;          // 落帧起点；-1 表示等于 from（list 模式）
    string pendingId = "";          // 当前请求的 id，完成时回 "DONE <id> ..."
    System.Collections.Generic.List<double[]> wins = new System.Collections.Generic.List<double[]>();
    System.Collections.Generic.List<string> winDirs = new System.Collections.Generic.List<string>();
    int curIdx = 0;

    public static double vNow = 0.0;   // 当前帧的虚拟播放时刻（探针门控用）
    double vtCur = 0.0;
    bool useCoarse = true;   // coarse<=0 时整段只走 1/fps 精确步长（粗步长会把游戏状态推崩，见 88 s 掉回主菜单）
    int written = 0;
    double grabMsSum = 0.0, grabRpSum = 0.0, grabWrSum = 0.0;
    int grabN = 0;
    bool waiting = false;
    int reqDone = 0;
    double nextPoll = 0.0;
    bool started = false, busy = false, finished = false, capIsCoarse = false;
    int dtGateSkips = 0;
    int resWaits = 0;
    bool highResSet = false;
    int nativeW = 1920, nativeH = 1080;
    double realStart = 0.0;
    const string LOGPATH = @"D:\HyperOrbit\tools\orbitprobe\orbitprobe.log";

    static void Log(string s)
    {
        try { File.AppendAllText(LOGPATH, DateTime.Now.ToString("HH:mm:ss.fff") + "  " + s + "\n"); } catch { }
    }

    void Start()
    {
        if (fps <= 0) fps = 60;
        useCoarse = coarse > 0.001;
        if (reqW < 16) reqW = 1920;
        if (reqH < 16) reqH = 1080;
        nativeW = reqW; nativeH = reqH;
        try { Directory.CreateDirectory(dir); } catch { }
        // 分辨率必须在帧驱动最早阶段钉死：否则会沿用上一次 SetResolution(480,270) 残留的窗口，
        // 出图变成 640x360（本轮已踩过），之后所有判据都会按错误高度换算。
        try
        {
            if (Screen.width != reqW || Screen.height != reqH)
            {
                PinRes(reqW, reqH);
                Log("RENDER pin resolution -> " + reqW + "x" + reqH + " (was " + Screen.width + "x" + Screen.height + ")");
            }
        }
        catch (Exception e) { Log("pin resolution failed: " + e.Message); }

        // 批量清单：每行 "from to dir [fps]"，按 from 升序执行
        if (!string.IsNullOrEmpty(listFile) && File.Exists(listFile))
        {
            var rows = new System.Collections.Generic.List<double[]>();
            var dirs = new System.Collections.Generic.List<string>();
            foreach (string raw in File.ReadAllLines(listFile))
            {
                string s = raw.Trim();
                if (s.Length == 0 || s.StartsWith("#")) continue;
                string[] p = s.Split(new char[] { ' ', '\t' }, StringSplitOptions.RemoveEmptyEntries);
                double f, t;
                if (p.Length < 3) continue;
                if (!double.TryParse(p[0], NumberStyles.Float, CultureInfo.InvariantCulture, out f)) continue;
                if (!double.TryParse(p[1], NumberStyles.Float, CultureInfo.InvariantCulture, out t)) continue;
                rows.Add(new double[] { f, t }); dirs.Add(p[2]);
            }
            // 升序排序（清单可能乱序写）
            for (int i = 0; i < rows.Count; i++)
                for (int j = i + 1; j < rows.Count; j++)
                    if (rows[j][0] < rows[i][0])
                    {
                        var tr = rows[i]; rows[i] = rows[j]; rows[j] = tr;
                        var td = dirs[i]; dirs[i] = dirs[j]; dirs[j] = td;
                    }
            wins = rows; winDirs = dirs;
            if (wins.Count > 0) { from = wins[0][0]; to = wins[0][1]; dir = winDirs[0]; }
            Log("RENDER list loaded windows=" + wins.Count + " first=[" + from + "," + to + "] dir=" + dir);
        }
        capFrom = from;   // list 模式：落帧起点就是 from（不走预热）
        // 6.275：常驻模式下 req.txt 会一次启动累积多条历史命令，重启后不能重放旧请求
        if (serve && !string.IsNullOrEmpty(reqFile) && File.Exists(reqFile))
        {
            int stale = 0;
            try
            {
                foreach (string raw in File.ReadAllLines(reqFile))
                {
                    string s0 = raw.Trim();
                    if (s0.Length > 0 && !s0.StartsWith("#")) stale++;
                }
            }
            catch { }
            reqDone = stale;
            Log("SERVE skip stale requests=" + reqDone);
        }
    }

    // 窗口化 1920x1080 在有任务栏的桌面上会被裁成 1920x1057，必须用全屏窗口模式才能拿到真正的 1080
    void PinRes(int w, int h)
    {
        try
        {
            if (Screen.width == w && Screen.height == h) return;
            Screen.SetResolution(w, h, FullScreenMode.FullScreenWindow);
        }
        catch (Exception e) { Log("PinRes " + w + "x" + h + " failed: " + e.Message); }
    }

    void ApplyWindow(int i)
    {
        from = wins[i][0]; to = wins[i][1]; dir = winDirs[i];
        capFrom = from;
        try { Directory.CreateDirectory(dir); } catch { }
        if (from < vtCur) from = vtCur;                                        // 不重抓已渲染过的时刻（重抓会多渲染一帧，把 DOTween 推前 1/60）
        if (from > vtCur - 1e-9 && from - vtCur <= 2.0 / fps) vtCur = from;   // 左沿对齐
        written = 0; grabMsSum = grabRpSum = grabWrSum = 0; grabN = 0;
        busy = false;
        if (from - vtCur > 2.0) { highResSet = false; capIsCoarse = useCoarse; Time.captureFramerate = Mathf.Max(1, Mathf.RoundToInt((float)(1.0 / coarse))); }
        Log("RENDER window " + i + "/" + wins.Count + " [" + from.ToString("F3", CultureInfo.InvariantCulture) + ","
            + to.ToString("F3", CultureInfo.InvariantCulture) + "] from t=" + vtCur.ToString("F3", CultureInfo.InvariantCulture) + " dir=" + dir);
    }

    void Update()
    {
        if (finished) return;
        Probe.ApplySetProps();
        Probe.ApplySetTex();
        scrConductor c = scrConductor.instance;
        if (c == null || c.song == null) return;

        if (waiting)
        {
            // 冻结态：timeScale=0 scroll 停住所有 tween/粒子，时钟也不推进，画面就是定格。
            // 只做两件事：把 songposition 继续钉在同一时刻，以及轮询请求文件 / TCP 命令。
            double pitch0 = (c.song.pitch > 0.0001f) ? (double)c.song.pitch : 1.0;
            c.dspTimeSong = AudioSettings.dspTime - (double)scrConductor.calibration_i - (vtCur + c.addoffset) / pitch0;
            if (serve) PumpTcp();
            if (Time.realtimeSinceStartup >= nextPoll) PollServe();
            return;
        }

        // 6.275 常驻模式：没给初始窗口时，等游戏进 PlayerControl 后直接冻结待命，只等 cap 命令。
        if (serve && !started && from < 0)
        {
            if (!Probe.phase2Played) return;
            scrController ctl0 = scrController.instance;
            if (ctl0 == null || ctl0.state != States.PlayerControl) return;
            started = true;
            // 必须接管输入，否则待命期间星球撞砖会 Fail（实测停在 Fail2，整段画面冻结、grabSeq 不动）
            RDC.auto = true;
            QualitySettings.vSyncCount = 0;
            Application.targetFrameRate = 1000;
            try { c.song.mute = true; } catch { }
            vtCur = Math.Max(0.0, c.songposition_minusi);
            EnterWait();
            Log("SERVE idle t=" + vtCur.ToString("F3", CultureInfo.InvariantCulture) + " waiting for cap on " + tcp);
            return;
        }

        if (!started)
        {
            if (!Probe.phase2Played) return;   // 载入画面阶段绝不能锚定（否则整段粗推都跑在 loading 上，出图全黑）
            // 等官方 checkpoint 从 States.Checkpoint 切进 PlayerControl（AETC 同款判据），
            // 此时 countdown/起点/场景初始化都已完成，才能锚定视觉时钟。
            scrController ctl = scrController.instance;
            if (useCheckpoint)
            {
                if (ctl == null || ctl.state != States.PlayerControl) return;
            }
            double sp = c.songposition_minusi;
            if (from > 2.0 && sp > from - 0.5) return;
            if (!useCheckpoint && !c.song.isPlaying && sp < -0.25) return;
            started = true;
            RDC.auto = true;
            realStart = Time.realtimeSinceStartup;
            QualitySettings.vSyncCount = 0;
            Application.targetFrameRate = 1000;
            try { c.song.mute = true; } catch { }
            vtCur = (sp > 0.0) ? sp : 0.0;
            capIsCoarse = useCoarse && (from - vtCur > 0.6);
            Time.captureFramerate = capIsCoarse ? Mathf.Max(1, Mathf.RoundToInt((float)(1.0 / coarse))) : fps;
            // 追赶段用低分辨率换速度，进窗口前 2 s 再切回原生分辨率（原生 = reqW x reqH，不用残留窗口尺寸）
            nativeW = reqW; nativeH = reqH;
            if (Screen.width != nativeW || Screen.height != nativeH)
            {
                PinRes(nativeW, nativeH);
                Log("RENDER fix resolution at anchor -> " + nativeW + "x" + nativeH + " (was " + Screen.width + "x" + Screen.height + ")");
            }
            if (capIsCoarse && from - vtCur > 4.0)
            {
                PinRes(480, 270);
                Log("RENDER fast-forward at 480x270 (native " + nativeW + "x" + nativeH + ")");
            }
            else { highResSet = true; }
            Log("RENDER start fps=" + fps + " catch_t=" + sp.ToString("F3", CultureInfo.InvariantCulture) + " coarse=" + coarse.ToString("F2", CultureInfo.InvariantCulture)
                + " screen=" + Screen.width + "x" + Screen.height + " window=[" + from.ToString("F2", CultureInfo.InvariantCulture)
                + "," + to.ToString("F2", CultureInfo.InvariantCulture) + "] dir=" + dir);
        }

        // 步长切换：离窗口还远就粗步长快推，进窗口前 0.6 s 切回精确 1/fps 并对齐到帧格
        if (!highResSet && from - vtCur <= 1.0)
        {
            highResSet = true;
            PinRes(nativeW, nativeH);
            Log("RENDER restore native " + nativeW + "x" + nativeH + " at t=" + vtCur.ToString("F2", CultureInfo.InvariantCulture));
        }
        bool wantCoarse = useCoarse && (from - vtCur > 0.6);
        if (wantCoarse != capIsCoarse)
        {
            capIsCoarse = wantCoarse;
            if (capIsCoarse)
            {
                Time.captureFramerate = Mathf.Max(1, Mathf.RoundToInt((float)(1.0 / coarse)));
            }
            else
            {
                Time.captureFramerate = fps;
                vtCur = Math.Round(vtCur * fps) / fps;
                if (vtCur < from - 0.5 / fps) vtCur = from;
                Log("RENDER switch to exact  t=" + vtCur.ToString("F4", CultureInfo.InvariantCulture));
            }
        }
        double dt = capIsCoarse ? coarse : 1.0 / fps;

        // 退出判据放在抓帧之前：抓帧会把 busy 置 true，放后面就永远轮不到判定
        // （这就是之前 rfrom==rto 时一路渲染到片尾的原因）
        if (to >= from - 1e-9 && written > 0 && vtCur > to + 1e-9 && !busy)
        {
            if (Probe.FastPipe) FlushFastPipe();
            Probe.FlushFrameDump();
            double el = Time.realtimeSinceStartup - realStart;
            Log("RENDER done frames=" + written + " wall=" + el.ToString("F1", CultureInfo.InvariantCulture)
                + "s  avg=" + (written / Math.Max(0.01, el)).ToString("F1", CultureInfo.InvariantCulture) + " fps"
                + " window=[" + from.ToString("F3", CultureInfo.InvariantCulture) + "," + to.ToString("F3", CultureInfo.InvariantCulture) + "]");
            try
            {
                File.WriteAllText(Path.Combine(dir, "done.txt"),
                    written + " " + from.ToString("F5", CultureInfo.InvariantCulture) + " " + to.ToString("F5", CultureInfo.InvariantCulture)
                    + " " + Screen.width + "x" + Screen.height + "\n");
            }
            catch { }
            if (serve)
            {
                ProbeServer.Out.Enqueue("DONE " + (pendingId.Length > 0 ? pendingId : "-") + " frames=" + written + " dir=" + dir
                    + " ms=" + Math.Round((Time.realtimeSinceStartup - realStart) * 1000.0));
                pendingId = "";
            }
            if (curIdx + 1 < wins.Count)
            {
                curIdx++;
                ApplyWindow(curIdx);   // 直接进下一个窗口，不暂停
                return;
            }
            if (serve) { EnterWait(); return; }
            finished = true;
            if (doExit) StartCoroutine(QuitAfter());
            return;
        }

        double pitch = (c.song.pitch > 0.0001f) ? (double)c.song.pitch : 1.0;
        c.dspTimeSong = AudioSettings.dspTime - (double)scrConductor.calibration_i - (vtCur + c.addoffset) / pitch;

        vNow = vtCur;
        // 6.273: 粗步长(0.25 s)切进精确步长后，Time.deltaTime 要过一帧才变成 1/fps；
        // 这一帧里「世界已按 0.25 s 走了 8 砖，而 songposition 被硬拉到 vtCur」，
        // 星球位置与事件时刻全部对不上（实测差 ~34 砖）。必须在 deltaTime 收敛后再抓，
        // 否则窗口首帧就是废帧（历史多段取证的首帧都可能中招）。
        if (!capIsCoarse && !busy)
        {
            double dtWant = 1.0 / fps;
            if (Math.Abs(Time.deltaTime - (float)dtWant) > 0.25 * dtWant)
            {
                dtGateSkips++;
                if (dtGateSkips <= 3 || dtGateSkips % 20 == 0)
                    Log(string.Format(CultureInfo.InvariantCulture,
                        "RENDER dtgate skip#{0} t={1:F4} deltaTime={2:F5} want={3:F5}",
                        dtGateSkips, vtCur, Time.deltaTime, dtWant));
                return;
            }
        }
        // 分辨率回切是异步的：没回到 1920x1080 就先别抓，也别推进时钟（否则整窗帧被吃掉）
        if (!busy && (Screen.width != nativeW || Screen.height != nativeH)
            && vtCur >= ((capFrom >= 0.0) ? capFrom : from) - 0.5)
        {
            resWaits++;
            if (resWaits <= 4) Log("RENDER wait res " + Screen.width + "x" + Screen.height + " -> " + nativeW + "x" + nativeH);
            if (resWaits == 4) PinRes(nativeW, nativeH);
            return;
        }
        if (!busy && vtCur >= ((capFrom >= 0.0) ? capFrom : from) - 1e-9 && vtCur <= to + 1e-9)
        {
            busy = true;
            StartCoroutine(Grab(written, vtCur));
            vtCur += dt;
            if (!capIsCoarse) vtCur = Math.Round(vtCur * fps) / fps;   // 吸附帧格，防浮点漂移吃掉窗口最后一帧
            return;
        }
        vtCur += dt;
        if (!capIsCoarse) vtCur = Math.Round(vtCur * fps) / fps;
        vNow = vtCur;
    }

    IEnumerator QuitAfter()
    {
        double t0 = Time.realtimeSinceStartup;
        while (Time.realtimeSinceStartup - t0 < 0.8) yield return null;
        Log("RENDER quit");
        Application.Quit();
    }

    void EnterWait()
    {
        waiting = true;
        Time.timeScale = 0f;            // 定格：tween/粒子全停，避免等待期间画面继续演化
        written = 0;
        grabMsSum = grabRpSum = grabWrSum = 0; grabN = 0;
        nextPoll = Time.realtimeSinceStartup + 0.25;
        Log("RENDER ready  t=" + vtCur.ToString("F3", CultureInfo.InvariantCulture) + "  waiting for " + reqFile);
    }

    // 6.275：把 TCP 收到的命令追加进请求文件，复用同一套「只处理新行」逻辑（逻辑单一，不会两条路径打架）
    void PumpTcp()
    {
        string cmd;
        bool got = false;
        while (ProbeServer.In.TryDequeue(out cmd))
        {
            cmd = (cmd ?? "").Trim();
            if (cmd.Length == 0) continue;
            try
            {
                Directory.CreateDirectory(dir);
                File.AppendAllText(reqFile, cmd + "\n");
                got = true;
                Log("SERVE recv: " + cmd);
            }
            catch (Exception e) { Log("SERVE write req fail " + e.Message); }
        }
        if (got) nextPoll = 0.0;
    }

    // 6.275 真跳转：用原版自己的 scrController.Scrub(floorNum)，而不是「只把 songposition 硬拉过去」。
    // 只拉时钟的话星球/拖尾/装饰状态还停在上一次的位置（实测 grabSeq 一直是 2、画面近黑）。
    bool SeekTo(double t)
    {
        try
        {
            scrController ctl = scrController.instance;
            scrLevelMaker lm = scrLevelMaker.instance;
            if (ctl == null || lm == null || lm.listFloors == null || lm.listFloors.Count < 2) return false;
            var fl = lm.listFloors;
            int lo = 0, hi = fl.Count - 1, best = 0;
            while (lo <= hi)
            {
                int mid = (lo + hi) / 2;
                double et = (fl[mid] != null) ? fl[mid].entryTime : 0.0;
                if (et <= t) { best = mid; lo = mid + 1; } else hi = mid - 1;
            }
            ctl.Scrub(best);
            return true;
        }
        catch (Exception e) { Log("SERVE seek fail " + e.Message); return false; }
    }

    // 6.363：setprop 实验面（黑盒定位 CB 槽语义用）
    System.Collections.Generic.List<Material> propMats = new System.Collections.Generic.List<Material>();
    double nextPropScan = 0.0;
    bool propLogged = false;

    void PollServe()
    {
        nextPoll = Time.realtimeSinceStartup + 0.25;
        if (string.IsNullOrEmpty(reqFile) || !File.Exists(reqFile)) return;
        string[] lines;
        try { lines = File.ReadAllLines(reqFile); } catch { return; }
        // 只处理「新追加」的行，历史行不重放
        int n = 0;
        for (int i = 0; i < lines.Length; i++)
        {
            string s = lines[i].Trim();
            if (s.Length > 0 && !s.StartsWith("#")) n++;
        }
        if (n <= reqDone) return;
        // 取第 reqDone+1 条有效行
        int seen = 0; string cmd = null;
        for (int i = 0; i < lines.Length; i++)
        {
            string s = lines[i].Trim();
            if (s.Length == 0 || s.StartsWith("#")) continue;
            if (seen == reqDone) { cmd = s; break; }
            seen++;
        }
        if (cmd == null) return;
        reqDone++;

        if (cmd.ToLowerInvariant() == "quit")
        {
            Log("RENDER serve quit by request");
            Application.Quit();
            return;
        }
        if (cmd.ToLowerInvariant() == "stat")
        {
            var c2 = scrConductor.instance;
            string st = "null"; int sq = -1, fl = -1;
            try { if (c2 != null) st = c2.songposition_minusi.ToString("F5", CultureInfo.InvariantCulture); } catch { }
            try { if (scrController.instance != null && scrController.instance.chosenPlanet != null && scrController.instance.chosenPlanet.currfloor != null) { sq = scrController.instance.chosenPlanet.currfloor.seqID; fl = scrController.instance.chosenPlanet.currfloor.seqID; } } catch { }
            ProbeServer.Out.Enqueue("STAT t=" + st + " seq=" + sq + " floor=" + fl
                + " state=" + (waiting ? "wait" : "run") + " written=" + written + " scale=" + Time.timeScale.ToString("F2", CultureInfo.InvariantCulture));
            return;
        }
        if (cmd.StartsWith("load\t", StringComparison.OrdinalIgnoreCase))
        {
            string[] lp = cmd.Split('\t');
            double nf = 0.0, nt = 0.0;
            if (lp.Length < 5
                || !double.TryParse(lp[3], NumberStyles.Float, CultureInfo.InvariantCulture, out nf)
                || !double.TryParse(lp[4], NumberStyles.Float, CultureInfo.InvariantCulture, out nt))
            {
                Log("RENDER bad load request: " + cmd);
                ProbeServer.Out.Enqueue("ERR bad load: " + cmd);
                return;
            }
            string newChart = lp[1].Trim();
            string newDir = lp[2].Trim();
            Time.timeScale = 1f;
            Time.captureFramerate = 0;
            try { if (scnEditor.instance != null) scnEditor.instance.SwitchToEditMode(); }
            catch (Exception e) { Log("SERVE SwitchToEditMode err: " + e.Message); }
            try { if (scrConductor.instance != null) scrConductor.instance.dspTimeSong = AudioSettings.dspTime; }
            catch { }
            Probe.CleanupFilters();
            try
            {
                if (Directory.Exists(newDir)) Directory.Delete(newDir, true);
                Directory.CreateDirectory(newDir);
            }
            catch { }
            dir = newDir;
            from = nf;
            capFrom = nf;
            to = nt;
            started = false;
            waiting = false;
            finished = false;
            busy = false;
            written = 0;
            grabMsSum = grabRpSum = grabWrSum = 0;
            grabN = 0;
            dtGateSkips = 0;
            resWaits = 0;
            vtCur = 0.0;
            highResSet = false;
            capIsCoarse = false;
            Probe.SwitchChart(newChart, newDir);
            return;
        }

        string[] p = cmd.Split(new char[] { ' ', '\t' }, StringSplitOptions.RemoveEmptyEntries);
        if (p.Length > 0 && p[0].ToLowerInvariant() == "cap")
        {
            var q = new string[p.Length - 1];
            Array.Copy(p, 1, q, 0, q.Length);
            p = q;
        }
        double f, t2;
        if (p.Length < 2 || !double.TryParse(p[0], NumberStyles.Float, CultureInfo.InvariantCulture, out f)
            || !double.TryParse(p[1], NumberStyles.Float, CultureInfo.InvariantCulture, out t2))
        {
            Log("RENDER bad request: " + cmd);
            ProbeServer.Out.Enqueue("ERR bad request: " + cmd);
            return;
        }
        if (p.Length >= 3) dir = p[2];
        if (p.Length >= 4) { int nf; if (int.TryParse(p[3], out nf) && nf > 0) fps = nf; }
        double preSec = pre;
        if (p.Length >= 5) { double pv; if (double.TryParse(p[4], NumberStyles.Float, CultureInfo.InvariantCulture, out pv)) preSec = Math.Max(0.0, pv); }
        pendingId = (p.Length >= 6) ? p[5] : "";
        if (p.Length >= 7) { double cv; if (double.TryParse(p[6], NumberStyles.Float, CultureInfo.InvariantCulture, out cv) && cv > 0.05) coarse = cv; }
        try { Directory.CreateDirectory(dir); } catch { }

        if (cmd.ToLowerInvariant() == "reset")
        {
            vtCur = 0.0;
            try
            {
                scrController c3 = scrController.instance;
                if (c3 != null) c3.Restart(true);
            }
            catch (Exception e) { Log("SERVE reset fail " + e.Message); }
            RDC.auto = true;
            waiting = true; Time.timeScale = 0f; nextPoll = Time.realtimeSinceStartup + 4.0;
            ProbeServer.Out.Enqueue("RESET ok");
            Log("SERVE reset -> rewind to 0");
            return;
        }

        // 6.275 不做 Scrub：ScrubToTime 会 StartEffect 重启当时活跃的 tween，实测把 82.4 s 的长白闪重新点燃后
        // 整段窗口被白覆盖且不衰减（85.5 段 pre=8：84/61/54 vs 从头播放 10.5/10.5/10.5）。
        // 这里改成与「从头播放」完全同语义的做法：粗步长 0.25 s/帧快推 + 低分辨率，进窗口前 2 s 切回 1080p 精确步长。
        if (f < vtCur - 1e-6)
        {
            ProbeServer.Out.Enqueue("ERR backward t=" + vtCur.ToString("F3", CultureInfo.InvariantCulture)
                + " > " + f.ToString("F3", CultureInfo.InvariantCulture) + " need reset");
            waiting = true; Time.timeScale = 0f; nextPoll = Time.realtimeSinceStartup + 0.25;
            Log("SERVE backward refused t=" + vtCur.ToString("F3", CultureInfo.InvariantCulture) + " target=" + f.ToString("F3", CultureInfo.InvariantCulture));
            return;
        }
        double preUse = Math.Min(preSec, Math.Max(0.0, f - vtCur));
        // 粗步长本身与时钟一致（song 和 tween 都按 captureFramerate 推进），所以快推到 f 前 0.8 s 再切精确即可；
        // 不做「提前 pre 秒进入精确」，那会把几十帧 1080p 白白烧掉。
        from = f;
        capFrom = f;
        to = t2;
        written = 0; grabMsSum = grabRpSum = grabWrSum = 0; grabN = 0;
        busy = false; waiting = false; dtGateSkips = 0; resWaits = 0;
        Time.timeScale = 1f;
        realStart = Time.realtimeSinceStartup;
        if (f - vtCur > 4.0)
        {
            PinRes(480, 270);
            capIsCoarse = true; highResSet = false;
            Time.captureFramerate = Mathf.Max(1, Mathf.RoundToInt((float)(1.0 / coarse)));
        }
        else
        {
            PinRes(nativeW, nativeH);
            capIsCoarse = false; highResSet = true;
            Time.captureFramerate = fps;
        }
        Log("RENDER window [" + f.ToString("F3", CultureInfo.InvariantCulture) + "," + t2.ToString("F3", CultureInfo.InvariantCulture)
            + "] ff=" + (capIsCoarse ? "coarse" : "exact") + " t=" + vtCur.ToString("F3", CultureInfo.InvariantCulture)
            + " pre=" + preUse.ToString("F2", CultureInfo.InvariantCulture)
            + " dir=" + dir + (pendingId.Length > 0 ? (" id=" + pendingId) : ""));
    }

    RenderTexture pipeRt = null;
    StreamWriter pipeIndex = null;
    Process pipeFfmpeg = null;
    ConcurrentQueue<byte[]> pipeQueue = null;
    ConcurrentQueue<byte[]> pipePool = null;
    AutoResetEvent pipeWake = null;
    Thread pipeThread = null;
    volatile bool pipeStop = false;
    Queue<AsyncGPUReadbackRequest> pipeReqs = null;
    int pipeW = 0, pipeH = 0, pipeFrameBytes = 0, pipeAllocCount = 0;

    void InitFastPipe(int w, int h)
    {
        QualitySettings.vSyncCount = 0;
        Application.targetFrameRate = -1;
        pipeW = w; pipeH = h;
        pipeFrameBytes = w * h * 4;
        pipeRt = new RenderTexture(w, h, 0, RenderTextureFormat.ARGB32)
        {
            antiAliasing = 1,
            useMipMap = false,
            autoGenerateMips = false,
            filterMode = FilterMode.Bilinear,
            wrapMode = TextureWrapMode.Clamp
        };
        pipeRt.Create();
        pipeIndex = new StreamWriter(Path.Combine(dir, "r_index.txt"), false, new UTF8Encoding(false), 65536);
        pipeReqs = new Queue<AsyncGPUReadbackRequest>();
        pipeQueue = new ConcurrentQueue<byte[]>();
        pipePool = new ConcurrentQueue<byte[]>();
        pipeAllocCount = 16;
        for (int i = 0; i < 16; i++) pipePool.Enqueue(new byte[pipeFrameBytes]);
        pipeWake = new AutoResetEvent(false);
        pipeStop = false;

        string ffExe = @"D:\ffmpeg-2025-08-20-git-4d7c609be3-full_build\bin\ffmpeg.exe";
        if (!File.Exists(ffExe)) ffExe = "ffmpeg";
        string mkvPath = Path.Combine(dir, "truth_lossless.mkv");
        var psi = new ProcessStartInfo
        {
            FileName = ffExe,
            Arguments = string.Format(CultureInfo.InvariantCulture,
                "-y -f rawvideo -pix_fmt rgba -s {0}x{1} -r {2} -i - -c:v libx264rgb -crf 0 -preset ultrafast -pix_fmt rgb24 \"{3}\"",
                w, h, Math.Max(1, fps), mkvPath),
            UseShellExecute = false,
            RedirectStandardInput = true,
            RedirectStandardError = true,
            CreateNoWindow = true
        };
        pipeFfmpeg = Process.Start(psi);
        pipeFfmpeg.ErrorDataReceived += (s, e) => { };
        pipeFfmpeg.BeginErrorReadLine();

        pipeThread = new Thread(() =>
        {
            try
            {
                Stream bs = pipeFfmpeg.StandardInput.BaseStream;
                while (!pipeStop || !pipeQueue.IsEmpty)
                {
                    byte[] frame;
                    if (pipeQueue.TryDequeue(out frame))
                    {
                        bs.Write(frame, 0, frame.Length);
                        if (pipePool.Count < 24) pipePool.Enqueue(frame);
                    }
                    else if (!pipeStop)
                    {
                        pipeWake.WaitOne(10);
                    }
                }
                bs.Flush();
            }
            catch (Exception ex)
            {
                Log("FASTPIPE writer err: " + ex.Message);
            }
        }) { IsBackground = true };
        pipeThread.Start();
        Log("FASTPIPE started (vSync=0, pooled) " + w + "x" + h + " @" + fps + "fps -> " + mkvPath);
    }

    byte[] RentPipeBuf()
    {
        byte[] buf;
        if (pipePool.TryDequeue(out buf)) return buf;
        if (pipeAllocCount < 24)
        {
            pipeAllocCount++;
            return new byte[pipeFrameBytes];
        }
        int spin = 0;
        while (!pipePool.TryDequeue(out buf) && spin++ < 500) Thread.Sleep(1);
        return buf ?? new byte[pipeFrameBytes];
    }

    void DrainPipeReqs()
    {
        if (pipeReqs == null) return;
        while (pipeReqs.Count > 0 && pipeReqs.Peek().done)
        {
            AsyncGPUReadbackRequest req = pipeReqs.Dequeue();
            if (!req.hasError)
            {
                byte[] buf = RentPipeBuf();
                req.GetData<byte>().CopyTo(buf);
                pipeQueue.Enqueue(buf);
                pipeWake.Set();
            }
        }
    }

    void FlushFastPipe()
    {
        if (pipeFfmpeg == null && pipeRt == null && pipeIndex == null) return;
        try
        {
            if (pipeReqs != null)
            {
                while (pipeReqs.Count > 0)
                {
                    AsyncGPUReadbackRequest req = pipeReqs.Dequeue();
                    req.WaitForCompletion();
                    if (!req.hasError)
                    {
                        byte[] buf = RentPipeBuf();
                        req.GetData<byte>().CopyTo(buf);
                        pipeQueue.Enqueue(buf);
                        pipeWake.Set();
                    }
                }
            }
            pipeStop = true;
            if (pipeWake != null) pipeWake.Set();
            if (pipeThread != null) { pipeThread.Join(30000); pipeThread = null; }
            if (pipeFfmpeg != null)
            {
                try { pipeFfmpeg.StandardInput.Close(); } catch { }
                pipeFfmpeg.WaitForExit(30000);
                try { pipeFfmpeg.Dispose(); } catch { }
                pipeFfmpeg = null;
            }
            if (pipeWake != null) { pipeWake.Close(); pipeWake = null; }
            if (pipeIndex != null) { pipeIndex.Flush(); pipeIndex.Close(); pipeIndex = null; }
            if (pipeRt != null) { pipeRt.Release(); UnityEngine.Object.Destroy(pipeRt); pipeRt = null; }
            Log("FASTPIPE flushed & closed");
        }
        catch (Exception ex)
        {
            Log("FASTPIPE flush err: " + ex.Message);
        }
    }

    IEnumerator Grab(int idx, double vt)
    {
        yield return new WaitForEndOfFrame();
        // 6.272: 在「这一帧已经渲染完、正在读像素」的瞬间取世界时间锚，
        // 它才是这帧像素真正对应的 chart 时间（label 的 vt 只是请求时刻，慢捕获下会超前）。
        string grabTag = Probe.TimeTag();
        double grabSong = -1.0; int grabSeq = -1;
        try { if (ADOBase.conductor != null) grabSong = ADOBase.conductor.songposition_minusi; } catch (Exception) { }
        try { if (scrController.instance != null) grabSeq = scrController.instance.currentSeqID; } catch (Exception) { }
        double tA = Time.realtimeSinceStartup;
        int w = Screen.width, h = Screen.height;
        if (Probe.NoDisk)
        {
            // 数据档：像素不要，只要时钟按 1/fps 推进（推进在 Update 里做），这里直接放行
            busy = false;
            written = idx + 1;
            if ((idx % 600) == 0)
                Log("RENDER nodisk frame " + idx + " t=" + vt.ToString("F3", CultureInfo.InvariantCulture));
            yield break;
        }
        if (Probe.FastPipe)
        {
            if (pipeFfmpeg == null || w != pipeW || h != pipeH)
            {
                if (pipeFfmpeg != null) FlushFastPipe();
                InitFastPipe(w, h);
            }
            ScreenCapture.CaptureScreenshotIntoRenderTexture(pipeRt);
            pipeReqs.Enqueue(AsyncGPUReadback.Request(pipeRt, 0, TextureFormat.RGBA32));
            DrainPipeReqs();
            pipeIndex.WriteLine(idx.ToString("D5", CultureInfo.InvariantCulture) + "\t" + vt.ToString("F5", CultureInfo.InvariantCulture) + "\t" + w + "x" + h
                + "\tgrabSong=" + grabSong.ToString("F5", CultureInfo.InvariantCulture) + "\tgrabSeq=" + grabSeq);
            if ((idx % 300) == 0) pipeIndex.Flush();
            busy = false;
            written = idx + 1;
            grabN++;
            if ((idx % 300) == 0)
            {
                double elp = Time.realtimeSinceStartup - realStart;
                Log("RENDER fastpipe frame " + idx + " t=" + vt.ToString("F4", CultureInfo.InvariantCulture)
                    + " elapsed=" + elp.ToString("F1", CultureInfo.InvariantCulture)
                    + "s rate=" + ((idx + 1) / Math.Max(0.01, elp)).ToString("F1", CultureInfo.InvariantCulture)
                    + " fps q=" + (pipeQueue != null ? pipeQueue.Count : 0) + " reqs=" + pipeReqs.Count);
            }
            yield break;
        }
        if (w != reqW || h != reqH) Log("WARN grab at " + w + "x" + h + " != req " + reqW + "x" + reqH);
        try {
            foreach (Camera mc in Camera.allCameras) {
                if (mc == null) continue;
                Log(string.Format(CultureInfo.InvariantCulture, "CAMPX t={0:F3} screen={1}x{2} rect={3:F0},{4:F0},{5:F0},{6:F0} ortho={7:F3} aspect={8:F3} depth={9:F1} name={10}",
                    vt, w, h, mc.pixelRect.x, mc.pixelRect.y, mc.pixelRect.width, mc.pixelRect.height, mc.orthographicSize, mc.aspect, mc.depth, mc.name));
            }
        } catch (System.Exception e0) { Log("CAMPX fail " + e0.Message); }
        try { Probe.DumpFx(Path.Combine(dir, "r_" + idx.ToString("D5", CultureInfo.InvariantCulture) + "_fx.txt"), vt); } catch (Exception ef) { Log("DumpFx fail " + ef.Message); }
        Texture2D tex = new Texture2D(w, h, TextureFormat.RGB24, false);
        double rpMs = 0.0, wrMs = 0.0;
        try
        {
            double tR = Time.realtimeSinceStartup;
            tex.ReadPixels(new Rect(0f, 0f, (float)w, (float)h), 0, 0);
            tex.Apply();
            rpMs = (Time.realtimeSinceStartup - tR) * 1000.0;
            byte[] raw = tex.GetRawTextureData();
            string stem = Path.Combine(dir, "r_" + idx.ToString("D5", CultureInfo.InvariantCulture));
            double tW = Time.realtimeSinceStartup;
            File.WriteAllBytes(stem + ".raw", raw);
            File.WriteAllText(stem + ".txt", w + " " + h + " RGB24 " + vt.ToString("F5", CultureInfo.InvariantCulture)
                + " grabSong=" + grabSong.ToString("F5", CultureInfo.InvariantCulture) + " grabSeq=" + grabSeq);
            File.AppendAllText(Path.Combine(dir, "r_index.txt"),
                idx.ToString("D5", CultureInfo.InvariantCulture) + "\t" + vt.ToString("F5", CultureInfo.InvariantCulture) + "\t" + w + "x" + h
                + "\tgrabSong=" + grabSong.ToString("F5", CultureInfo.InvariantCulture) + "\tgrabSeq=" + grabSeq + "\n");
            wrMs = (Time.realtimeSinceStartup - tW) * 1000.0;
        }
        catch (Exception e) { Log("Grab FAILED " + idx + ": " + e.Message); }
        UnityEngine.Object.Destroy(tex);
        busy = false;
        written = idx + 1;
        double totalMs = (Time.realtimeSinceStartup - tA) * 1000.0;
        grabMsSum += totalMs; grabRpSum += rpMs; grabWrSum += wrMs; grabN++;
        if (true)
        {
            double el = Time.realtimeSinceStartup - realStart;
            Log("RENDER frame " + idx + " t=" + vt.ToString("F4", CultureInfo.InvariantCulture) + " |GRAB" + grabTag + " elapsed=" + el.ToString("F1", CultureInfo.InvariantCulture)
                + "s rate=" + ((idx + 1) / Math.Max(0.01, el)).ToString("F1", CultureInfo.InvariantCulture) + " fps"
                + " | capture avg=" + (grabMsSum / grabN).ToString("F1", CultureInfo.InvariantCulture) + "ms (readpixels "
                + (grabRpSum / grabN).ToString("F1", CultureInfo.InvariantCulture) + "ms, write "
                + (grabWrSum / grabN).ToString("F1", CultureInfo.InvariantCulture) + "ms)"
                + " state=" + ((scrController.instance != null) ? scrController.instance.state.ToString() : "null")
                + " auto=" + RDC.auto);
        }
    }
}

// ===== 6.275 常驻控制通道（TCP 行协议）=====
// 目的：游戏只启动/载谱一次，之后每次取证只是「跳到 t -> 渲染 N 帧」，秒级返回。
// 协议（一行一条，空格分隔）：
//   cap <from> <to> <dir> [fps] [pre] [id]   -> 回 "DONE <id> frames=N dir=... ms=..."
//   stat                                     -> 回 "STAT t=... seq=... state=..."
//   ping                                     -> 回 "PONG"
// 说明：用裸 TCP 而不是 RFC6455 帧，客户端（PowerShell/python）一行一读最省事，语义等价。
public static class ProbeServer
{
    public static System.Collections.Concurrent.ConcurrentQueue<string> In = new System.Collections.Concurrent.ConcurrentQueue<string>();
    public static System.Collections.Concurrent.ConcurrentQueue<string> Out = new System.Collections.Concurrent.ConcurrentQueue<string>();
    static System.Net.Sockets.TcpListener lis = null;
    static bool started = false;
    const string LOGPATH = @"D:\HyperOrbit\tools\orbitprobe\orbitprobe.log";

    static void L(string s) { try { File.AppendAllText(LOGPATH, DateTime.Now.ToString("HH:mm:ss.fff") + "  " + s + "\n"); } catch { } }

    public static void Start(string spec)
    {
        if (started) return;
        started = true;
        string host = "127.0.0.1"; int port = 7777;
        try
        {
            string[] a = spec.Split(':');
            if (a.Length >= 1 && a[0].Trim().Length > 0) host = a[0].Trim();
            if (a.Length >= 2) int.TryParse(a[1].Trim(), out port);
        }
        catch { }
        System.Threading.Thread th = new System.Threading.Thread(delegate ()
        {
            try
            {
                lis = new System.Net.Sockets.TcpListener(System.Net.IPAddress.Parse(host), port);
                lis.Start();
                L("TCP listen " + host + ":" + port);
                while (true)
                {
                    System.Net.Sockets.TcpClient cli = lis.AcceptTcpClient();
                    System.Threading.Thread c = new System.Threading.Thread(delegate () { ServeClient(cli); });
                    c.IsBackground = true; c.Start();
                }
            }
            catch (Exception e) { L("TCP fail " + e.Message); }
        });
        th.IsBackground = true;
        th.Start();
    }

    static void ServeClient(System.Net.Sockets.TcpClient cli)
    {
        try
        {
            cli.NoDelay = true;
            System.IO.StreamReader rd = new System.IO.StreamReader(cli.GetStream());
            System.IO.StreamWriter wr = new System.IO.StreamWriter(cli.GetStream());
            wr.AutoFlush = true;
            string line;
            while ((line = rd.ReadLine()) != null)
            {
                line = line.Trim();
                if (line.Length == 0) continue;
                if (line.ToLowerInvariant() == "quit") { wr.WriteLine("BYE"); wr.Flush(); break; }
                if (line.ToLowerInvariant() == "ping") { wr.WriteLine("PONG"); continue; }
                In.Enqueue(line);
                // 同步等待主线程处理完（cap/stat 都只回一行）
                string reply = null;
                double t0 = DateTime.Now.Ticks / 1e7;
                while (reply == null && (DateTime.Now.Ticks / 1e7 - t0) < 600.0)
                {
                    if (Out.TryDequeue(out reply)) break;
                    System.Threading.Thread.Sleep(10);
                }
                if (reply == null) reply = "TIMEOUT";
                wr.WriteLine(reply);
            }
            cli.Close();
        }
        catch (Exception e) { L("TCP client err " + e.Message); }
    }
}

