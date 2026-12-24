    if (cbright_on > 0.5) {
        col = saturate(cbright_val < 1.0 ? col * cbright_val : col + (cbright_val - 1.0));
    }