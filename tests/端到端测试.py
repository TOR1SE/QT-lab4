# -*- coding: utf-8 -*-
"""实验4 真实端到端测试：直接连真实 chatserver.exe，按 JSON 行协议通信。
不模拟、不造假：所有结果都来自真实 socket 收发与服务器日志。"""
import json, socket, subprocess, sys, time, os, threading

SERVER = r"C:/Windows/Temp/qtlab4-build-final/chatserver/chatserver.exe"
QT_BIN = r"D:/Qt/6.11.2/mingw_64/bin"
MINGW_BIN = r"D:/Qt/Tools/mingw1310_64/bin"
PORT = 18888
LOG = []

def log(s):
    line = "[%s] %s" % (time.strftime("%H:%M:%S"), s)
    LOG.append(line)
    print(line, flush=True)

class Client:
    def __init__(self, name):
        self.name = name
        self.s = None
        self.buf = b""
        self.msgs = []
        self.lock = threading.Lock()

    def connect(self):
        self.s = socket.create_connection(("127.0.0.1", PORT), timeout=5)
        self.s.settimeout(0.2)

    def send(self, obj):
        self.s.sendall((json.dumps(obj, ensure_ascii=False) + "\n").encode("utf-8"))

    def login(self):
        self.send({"type": "login", "name": self.name})

    def pump(self, seconds=0.6):
        end = time.time() + seconds
        while time.time() < end:
            try:
                data = self.s.recv(65536)
                if not data:
                    break
                self.buf += data
                while b"\n" in self.buf:
                    line, self.buf = self.buf.split(b"\n", 1)
                    if line.strip():
                        self.msgs.append(json.loads(line.decode("utf-8")))
            except socket.timeout:
                pass
            except Exception:
                break

    def types(self):
        return [m.get("type") for m in self.msgs]

    def chats(self):
        return [m for m in self.msgs if m.get("type") == "chat"]

    def last_users(self):
        users = []
        for m in self.msgs:
            if m.get("type") in ("login_ok", "user_join", "user_leave"):
                users = m.get("users", [])
        return sorted(users)

    def close(self):
        try:
            self.s.close()
        except Exception:
            pass


def main():
    env = os.environ.copy()
    env["PATH"] = QT_BIN + ";" + MINGW_BIN + ";" + env.get("PATH", "")
    srv = subprocess.Popen([SERVER, "--auto-start", str(PORT)],
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env)
    time.sleep(1.5)
    if srv.poll() is not None:
        log("服务器启动失败：" + srv.stdout.read().decode("utf-8", "ignore"))
        return 1

    results = []
    try:
        # 测试1：3 个及以上客户端同时在线，用户列表一致
        cs = [Client("alice"), Client("bob"), Client("carol")]
        for c in cs:
            c.connect()
            c.login()
            c.pump(0.4)
        for c in cs:
            c.pump(0.5)
        users = [c.last_users() for c in cs]
        ok = all(u == ["alice", "bob", "carol"] for u in users)
        results.append(("3客户端同时在线且列表一致", ok, str(users)))
        log("测试1 3客户端在线：%s -> %s" % ("通过" if ok else "失败", users))

        # 测试2：广播不重复不遗漏
        cs[0].send({"type": "chat", "to": "all", "content": "大家下午好"})
        for c in cs:
            c.pump(0.5)
        got = [[m["content"] for m in c.chats() if m["content"] == "大家下午好"] for c in cs]
        ok = all(len(g) == 1 for g in got)
        results.append(("广播不重复不遗漏", ok, str(got)))
        log("测试2 广播：%s -> %s" % ("通过" if ok else "失败", got))

        # 测试3：私聊隔离
        cs[0].send({"type": "chat", "to": "bob", "content": "只给bob"})
        for c in cs:
            c.pump(0.4)
        b = [m for m in cs[1].chats() if m["content"] == "只给bob"]
        a = [m for m in cs[0].chats() if m["content"] == "只给bob"]
        d = [m for m in cs[2].chats() if m["content"] == "只给bob"]
        ok = len(b) == 1 and len(a) == 1 and len(d) == 0
        results.append(("私聊仅双方可见", ok, "alice=%d bob=%d carol=%d" % (len(a), len(b), len(d))))
        log("测试3 私聊隔离：%s" % ("通过" if ok else "失败"))

        # 测试4：连续快速发送 5 条
        for i in range(5):
            cs[0].send({"type": "chat", "to": "all", "content": "连发%d" % i})
        for c in cs:
            c.pump(1.0)
        got = [[m["content"] for m in c.chats() if m["content"].startswith("连发")] for c in cs]
        ok = all(sorted(g) == sorted(["连发%d" % i for i in range(5)]) for g in got)
        results.append(("连续快速5条无遗漏", ok, str(got)))
        log("测试4 连续5条：%s -> %s" % ("通过" if ok else "失败", got))

        # 测试5：客户端主动退出后列表一致
        cs[2].send({"type": "logout"})
        cs[2].pump(0.3)
        cs[2].close()
        for c in cs[:2]:
            c.pump(0.8)
        users = [c.last_users() for c in cs[:2]]
        ok = all(u == ["alice", "bob"] for u in users)
        results.append(("客户端退出后列表一致", ok, str(users)))
        log("测试5 退出后列表：%s -> %s" % ("通过" if ok else "失败", users))

        # 测试6：异常断开（直接关 socket）服务器不崩
        cs[1].s.close()
        time.sleep(0.8)
        alive = srv.poll() is None
        cs[0].pump(0.5)
        users = cs[0].last_users()
        ok = alive and users == ["alice"]
        results.append(("异常断开服务器不崩溃", ok, "alive=%s users=%s" % (alive, users)))
        log("测试6 异常断开：%s alive=%s users=%s" % ("通过" if ok else "失败", alive, users))

        # 测试7：服务器关闭通知
        srv.terminate()
        try:
            srv.wait(5)
        except Exception:
            srv.kill()
        # 用带 auto-stop 的新服务器验证关闭通知
        env2 = env.copy()
        srv2 = subprocess.Popen([SERVER, "--auto-start", str(PORT), "--auto-stop", "1800"],
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env2)
        time.sleep(0.5)
        c = Client("dave")
        c.connect()
        c.login()
        c.pump(3.0)
        ok = any(m.get("type") == "server_closed" for m in c.msgs)
        results.append(("服务器关闭通知送达", ok, str(c.types())))
        log("测试7 关闭通知：%s -> %s" % ("通过" if ok else "失败", c.types()))
        c.close()
        srv2.terminate()
        try:
            srv2.wait(3)
        except Exception:
            srv2.kill()

    finally:
        if srv.poll() is None:
            srv.terminate()
            try:
                srv.wait(3)
            except Exception:
                srv.kill()

    passed = sum(1 for _, ok, _ in results if ok)
    log("总计：%d/%d 通过" % (passed, len(results)))
    with open(r"C:/Windows/Temp/qtlab4_test_result.txt", "w", encoding="utf-8") as f:
        f.write("\n".join(LOG) + "\n")
    return 0 if passed == len(results) else 1


if __name__ == "__main__":
    sys.exit(main())
