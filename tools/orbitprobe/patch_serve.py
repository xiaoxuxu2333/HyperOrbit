import io
p='OrbitProbe.cs'
s=open(p,encoding='utf-8').read()
cls = '''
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
    const string LOGPATH = @"D:\\HyperOrbit\\tools\\orbitprobe\\orbitprobe.log";

    static void L(string s) { try { File.AppendAllText(LOGPATH, DateTime.Now.ToString("HH:mm:ss.fff") + "  " + s + "\\n"); } catch { } }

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
'''
if 'class ProbeServer' in s:
    print('already patched')
else:
    s = s.rstrip() + "\n" + cls
    open(p,'w',encoding='utf-8').write(s)
    print('appended, size', len(s))
