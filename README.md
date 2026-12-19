# Jogo — Survivors

Jogo 2D de sobrevivência desenvolvido em C++ com raylib. O jogador escolhe uma personagem, enfrenta vagas de inimigos, recolhe XP e desbloqueia melhorias.

## Requisitos

- C++14 ou superior.
- [raylib](https://www.raylib.com/) instalada e compilável com o compilador escolhido.
- GNU Make / MinGW Make no Windows.
- Windows 10/11 ou Linux com as dependências gráficas da raylib.
- Recursos do jogo presentes na diretoria `assets/`.

O projeto inclui o cabeçalho `json.hpp`; não é necessário instalar separadamente a biblioteca nlohmann/json.

## Compilar no Windows

O Makefile está preparado para o ambiente MinGW/w64devkit. Ajusta os caminhos se a tua instalação da raylib estiver noutro local.

1. Instala a raylib e o w64devkit.
2. Abre um terminal na raiz do repositório.
3. Executa:

```powershell
C:\raylib\w64devkit\bin\mingw32-make.exe jogo PROJECT_NAME=jogo RAYLIB_PATH=C:/raylib/raylib
```

O executável gerado chama-se `jogo.exe`. Para o executar:

```powershell
.\jogo.exe
```

Se o compilador ou a raylib estiverem instalados noutros diretórios, altera `COMPILER_PATH` e `RAYLIB_PATH` no comando ou no Makefile.

## Compilar no Linux

Com a raylib instalada no sistema:

```bash
make jogo RAYLIB_PREFIX=/usr/local RAYLIB_H_INSTALL_PATH=/usr/local/include RAYLIB_INSTALL_PATH=/usr/local/lib RAYLIB_RELEASE_PATH=/usr/local/lib
```

As dependências de desenvolvimento da raylib (OpenGL, X11/Wayland e áudio) também têm de estar instaladas.

## Controlos

| Tecla | Ação |
|---|---|
| WASD ou setas | Mover a personagem |
| Shift | Correr enquanto existe stamina |
| Espaço | Ataque de área do Cavaleiro |
| Esc ou P | Pausar |
| F1 | Mostrar/ocultar colisores |
| 1, 2 ou 3 | Escolher uma melhoria |
| Enter | Avançar nos menus |
| R | Recomeçar após a derrota |

O Mago dispara automaticamente contra inimigos próximos e consome mana por disparo. A mana regenera ao longo do tempo.

## Estrutura do projeto

- `main.cpp` — inicialização da janela e ciclo principal.
- `src/game.h` — estados, estatísticas e tipos partilhados.
- `src/game_rules.h` — regras determinísticas de XP, dano e mana.
- `src/jogo.cpp` — ciclo de vida e coordenação da partida.
- `src/player.cpp` — movimento, colisões e carregamento de sprites.
- `src/enemies.cpp` — criação, IA, dano, animação vetorial e libertação dos inimigos.
- `src/combat.cpp` — ataques, projéteis, habilidades, XP e drops.
- `src/progression.cpp` — níveis, raridades e melhorias.
- `src/map.cpp` — carregamento, validação, colisores e desenho do mapa.
- `src/camera.cpp` — atualização da câmara.
- `src/game_ui.cpp` — HUD e cartas de melhoria.
- `src/menu_main.cpp`, `src/menu_player.cpp`, `src/pause.cpp`, `src/options.cpp` — menus e ecrãs auxiliares.
- `assets/maps/` — mapa exportado do Tiled.
- `assets/tilesets/` — atlas gráfico do mapa.
- `assets/players/` — spritesheets das personagens.
- `tests/` — testes automatizados das regras sem dependência da raylib.

## Testes e integração contínua

Os testes das regras cobrem progressão de XP, dano, mana, morte de inimigos, colisões AABB e validação de GIDs. São compilados com C++14:

```bash
g++ -std=c++14 -Wall -Wextra -pedantic tests/test_game_rules.cpp -o test_game_rules
./test_game_rules
```

O GitHub Actions executa estes testes e tenta também compilar o jogo completo com raylib em Linux em cada push para branches de correção e em pull requests para `main`.

## Recursos necessários

O carregamento do mapa espera `assets/maps/map.json` e `assets/tilesets/tiles.png`. As personagens precisam das spritesheets `IDLE.png`, `WALK.png` e `RUN.png` nos respetivos diretórios. Os inimigos têm representações vetoriais próprias e não dependem de sprites externos.
