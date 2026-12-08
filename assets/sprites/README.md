# Sprites

Coloque aqui os PNGs referenciados pelas salas (`assets/rooms/*.room`) e pelos atores
(`assets/actors/*.actor`). Os caminhos nos clips são relativos a esta pasta; subpastas
funcionam (por exemplo, `cenario/porta.png`).

O player compartilhado (`assets/actors/player.actor`) usa `player_idle.png`,
`player_esquerda.png`, `player_direita.png`, `player_cima.png` e `player_baixo.png`.

Quadros, margens, velocidade e tamanho visual de cada clip estão descritos em
[Sprites e animações](../../docs/GAME_DESIGN.md#sprites-e-animações) no guia de game design.
Um PNG ausente ou com corte inválido aparece no jogo como um quadriculado roxo e preto. Depois
de trocar um PNG com o jogo aberto, use `reload` no modo DEBUG.

Os playgrounds usam PNGs sintéticos gerados por `scripts/make_playground_art.py` (Python 3, sem
dependências; `--check` confere os bytes e roda no `ctest`): `playground/` (sala `door`) e
`cenario/stage_*.png` (sala `stage`). Não edite esses PNGs à mão: mude o script e rode-o de novo.

A arte do `stage` é PNG indexado (paleta de até 16 cores, transparência por `tRNS`) e pequeno: um
pixel do PNG vale 4 unidades da sala, e a sala desenha cada camada no tamanho do `size` (vizinho
mais próximo, `image.pixelated = 1`). Assim os arquivos ficam em dezenas de KB mesmo com os blocos
sem compressão que mantêm os bytes iguais em qualquer máquina.

| Arquivo | PNG | Desenhado | Uso no `stage` |
| --- | --- | --- | --- |
| `cenario/stage_sky.png` | 400 × 180 | 1600 × 720 | camada `back`, fator 0,2: degradê opaco |
| `cenario/stage_hills.png` | 480 × 180 | 1920 × 720 | camada `back`, fator 0,5: colinas, transparente acima delas |
| `cenario/stage_ground.png` | 640 × 180 | 2560 × 720 (a sala) | camada `back`, fator 1: chão a partir de y = 280, parede com janela em `400,60,160,120` e cerca em `1500,300,64,200`; transparente acima do horizonte |
| `cenario/stage_foliage.png` | 640 × 180 | 2560 × 720 (a sala) | camada `front`, fator 1,3: três arbustos sobre a borda de baixo, o resto transparente |
| `cenario/stage_pillar.png` | 24 × 75 | 96 × 300 (`bounds`) | objeto `pillar`, `baseline = 296`: transparente dos lados do fuste e abaixo da baseline |

Céu, colinas e chão têm uma régua: a marca *k* fica em x = 128·*k* (unidades da camada), com 8 de
largura e 8·(*k* + 1) de comprimento, pendurada do topo no céu, subindo do horizonte (y = 280) nas
colinas e subindo da borda de baixo no chão. O comprimento diz qual marca é qual: a câmera da sala
desloca as três camadas em 256, 640 e 1280, múltiplos de 128, e marcas iguais deixariam o primeiro
e o último quadro idênticos. Cada cor opaca pertence a um arquivo só e nunca é a do quadriculado de
arte ausente, a de um desenho de debug ou a do player: o script se recusa a gerar se for.
