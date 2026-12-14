# NellGame — Template Nell + raylib (Desktop & iOS)

Template genérico para criar jogos em **Nell + raylib** que compilam para **macOS/Desktop** e **iOS** (via `ghera/raylib-iOS` com ANGLE/Metal).

## Estrutura

- `game.nell`: lógica compartilhada do jogo (`game_load_audio`, `game_ready`, `game_update`, `game_destroy`).
- `main_desktop.nell`: ponto de entrada Desktop (`main()` com loop `while !window_should_close()`).
- `main_ios.nell`: callbacks iOS (`ios_ready`, `ios_update(view_size_changed: bool)`, `ios_destroy`).
- `assets/`: pasta de recursos (imagens, áudios, fontes). No iOS, toda a pasta é copiada para dentro do `.app`.
- `build_ios_c.sh`: transpila `main_ios.nell` + `game.nell` para `Generated/Game.c`.
- `run_desktop.sh`: compila e executa a versão Desktop em `build/game`.
- `fetch_frameworks.sh`: baixa os XCFrameworks pré-compilados (`raylib`, `libEGL`, `libGLESv2`) para `Frameworks/`.
- `NellGame.xcodeproj`: projeto Xcode que executa `build_ios_c.sh` automaticamente no build.

## Criando um novo projeto

A partir da pasta do template:

```sh
./new_project.sh ~/codes/games/MeuJogo MeuJogo com.exemplo.meujogo
```

Argumentos:
1. `<destino>`: diretório do novo projeto (obrigatório).
2. `[NomeDoApp]`: nome do target/app (opcional; padrão = nome da pasta destino).
3. `[bundle.id]`: Bundle Identifier iOS (opcional; padrão = `com.example.<nome>`).

## Rodando no Desktop

```sh
./run_desktop.sh
```

Para apenas compilar sem abrir a janela:

```sh
./run_desktop.sh --build-only
```

## Rodando no iOS (Xcode)

1. Baixe os frameworks do `raylib-iOS` (uma vez por projeto):
   ```sh
   ./fetch_frameworks.sh
   ```
2. Abra o projeto no Xcode:
   ```sh
   open NellGame.xcodeproj
   ```
3. Selecione o scheme **NellGame** e um Simulador (para rodar em iPhone físico, selecione seu **Team** em *Signing & Capabilities*).
4. Pressione **Run (Cmd+R)**. Edições em `game.nell` ou `main_ios.nell` regeneram `Generated/Game.c` automaticamente.

## Regras importantes para compatibilidade iOS

- **Sem loop `while` no iOS:** o iOS controla o loop de frames; coloque a lógica de um frame em `game_update(view_size_changed: bool)` e inicialização em `game_ready()`.
- **Caminhos de assets:** sempre carregue arquivos com caminho relativo a partir da raiz do projeto (`"assets/arquivo.ext"`). No iOS, `main_ios.nell` executa `ChangeDirectory(GetApplicationDirectory())` na inicialização.
- **Áudio em background:** carregue sons dentro de `game_load_audio()` e proteja chamadas de `play_sound` / `unload_sound` com `if audio_ready() { ... }`. No iOS, `main_ios.nell` dispara `game_load_audio()` via GCD fora da main thread para evitar deadlock no `AudioToolbox` do Simulador.
- **Globais em C11:** variáveis globais em Nell só podem ter inicializadores constantes em tempo de compilação (use `var x: Vector2` sem valor e inicialize dentro de `game_ready()`).
- **Intervalos inclusivos:** em Nell, `for 0..4` itera de `0` até `4` inclusive (`5` elementos).
