    if (heat_on > 0.5) {
        float2 uvh = i.uv;
        float3 ch = SceneColAt(uvh);
        // Unity 的 v 自下而上，我方 i.uv.y 自上而下 ⇒ g 分量要取反（同 FX_Mirror 的坑）
        col = SceneColAt(uvh + float2(ch.r, -ch.g) / max(heat_dis, 1e-6));
    }