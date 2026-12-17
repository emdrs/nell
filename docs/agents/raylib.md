# Raylib em Nell

`import "raylib"` carrega `libs/raylib.nell`. O binding usa headers Raylib, Raymath e rlgl e tenta configurar flags com `pkg-config --cflags --libs raylib`, recorrendo a `-lraylib` quando necessário. Instale uma versão compatível da Raylib, seus headers e dependências para a plataforma. Em emissão apenas de C, forneça as flags manualmente na compilação.

```nell
import "raylib"

func main() -> int {
    init_window(800, 450, "Nell")
    set_target_fps(60)
    while !window_should_close() {
        begin_drawing()
        clear_background(.RAYWHITE)
        draw_text("Ola", 20, 20, 20, .DARKGRAY)
        end_drawing()
    }
    close_window()
    return 0
}
```

O binding usa nomes `snake_case`, tipos Nell como `Vector2`, `Color` e `Rectangle`, constantes contextuais como `.WHITE`, parâmetros padrão e algumas sobrecargas. Consulte as assinaturas reais em `libs/raylib.nell`. A conversão para structs C ocorre nos wrappers e não deve ser presumida para chamadas diretas. `examples/raylib_demo.nell` demonstra entrada, tempo de frame, vetores e desenho.

Carregue e libere texturas com `load_texture` e `unload_texture`. `draw_text` e `measure_text` usam a fonte padrão. Um wrapper `load_font` não foi localizado. Para fontes personalizadas confira o binding e use C quando necessário. Inicialize áudio com `init_audio_device`, carregue e reproduza sons ou música, chame os respectivos `unload_*` e encerre com `close_audio_device`. Atualize música em streaming conforme a API usada. Shaders usam funções como `load_shader`, `set_shader_value_*`, `begin_shader_mode`, `end_shader_mode` e `unload_shader`. Confira nomes e parâmetros no binding antes de usar.

Libere recursos antes de encerrar seus dispositivos e evite liberar duas vezes handles copiados. Para funções não adaptadas, inclua ou utilize a API Raylib dentro de `#C` e converta explicitamente os valores para os tipos C. `examples/templates/raylib/README.md` descreve desktop e iOS. O fluxo gráfico, áudio e iOS dependem de ambiente e dispositivos disponíveis.
