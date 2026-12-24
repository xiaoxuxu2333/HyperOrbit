    if (mirror_on > 0.5) {
        //   ⚠ y 轴：Unity 的 uv.y 自下而上，我方 i.uv.y 自上而下 ⇒ 翻转条件相反
        //   （真值 temp\\mir 反查：输出左上象限 = 原图左下象限上下翻 ⇒ 源在 v<0.5 侧）
        float2 muv = i.uv;
        muv.x = (muv.x > 0.5) ? (1.0 - muv.x) : muv.x;
        muv.y = (muv.y < 0.5) ? (1.0 - muv.y) : muv.y;
        col = SceneColAt(muv);
    }