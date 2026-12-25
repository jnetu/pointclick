# M2 — Fundo, camadas e hotspots: plano de execução

**Data:** 14/11/2026 · **Origem:** `docs/ROADMAP.md`, seção 5 (M2) · **Estado:** **concluído em 25/12/2026**, 36 de 38 tarefas; M2-14 e M2-15, opcionais, não foram feitas e seguem como itens abertos no `docs/ROADMAP.md`, seção 5. Este arquivo fica como **histórico**: o estado atual do projeto está no `docs/ROADMAP.md` ·
**Tamanho:** 38 micro-tarefas, cerca de 6 a 9 dias de trabalho (S ≤ 1 h, M ≤ meio dia, L ≤ 1 dia).

Este documento fatia o M2 em passos pequenos, cada um com **o que toca**, **quando está pronto** e
**qual teste prova**. A ordem foi pensada para aparecer arte na tela cedo (marco A, depois da
M2-10) e para cada tarefa deixar o `ctest` verde: dá para parar em qualquer ponto sem deixar a
engine quebrada. Marque `- [x]` aqui conforme as tarefas terminarem.

---

## 1. Ponto de partida (conferido no código)

- A sala é **cor chapada + guias**: `RoomBackdropRenderer::draw` pinta parede, chão, raios e linhas
  de perspectiva a partir de `Room::wallColor` etc. Não existe imagem de fundo.
- Objeto **sem clip** vira um retângulo colorido com contorno (`EntityRenderer::drawObject`, o
  placeholder que o D10 deixou "até o M2"). Não há como ter uma área clicável invisível.
- Profundidade: `SceneObject::depth()` = `bounds.y + bounds.h` (o pé do retângulo). **Uma só função**
  serve ao desenho (`SceneRenderer`, `std::stable_sort` ascendente, o player entra com `feet.y`) e ao
  picking (`pickInteractiveObject`, `Interaction.cpp:163`, que escolhe na ordem visual inversa).
- Picking só considera objeto **visível e com regra** (`hasRulesForObject`); o ponto aproximado de
  um objeto não sólido é o pé de `bounds` (`interactionApproachPoint`, `Interaction.cpp:183`).
- Câmera: viewport fixa 1280×720 (`World`), sala maior rola; `Camera::interpolatedPosition(alpha)`
  é o deslocamento que todo desenho do mundo subtrai.
- `SpriteLibrary::draw(clip, retângulo destino, tempo)` já desenha PNG inteiro, folha cortada,
  espelhado e com o quadriculado roxo quando falta arte. **Uma camada pode reaproveitar `SpriteClip`
  como descrição da imagem** sem tocar na biblioteca.
- `RoomFiles::load` é uma cadeia de `if` por chave (`RoomFiles.cpp:148-164`); `Room::validationIssue`
  devolve `RoomValidationIssue{subject, index, field}` e o loader só traduz para a linha.
- `ArtCheck::warnings` confere clips de player e de objetos; `DebugOverlay.cpp:86` desenha
  contorno de colisão e ID de cada objeto atrás do editor.
- Estado de partida: `SessionState` guarda visibilidade/colisão/animação **por objeto**. Isso já
  serve a hotspots, desde que **um hotspot seja um objeto** (ver D2).

## 2. Objetivo e fora de escopo

**Objetivo:** o designer pinta uma sala em PNGs (fundo, paralaxe, primeiro plano), coloca áreas
clicáveis invisíveis sobre a arte, e faz o player passar atrás de objetos altos, tudo pelos
arquivos `.room`, com picking e desenho usando a mesma profundidade, avisos de arte ausente e
nenhum desenho de diagnóstico na build de loja.

**Fora de escopo (cada item tem onde entra depois):**

| Fora | Por quê / onde |
| --- | --- |
| Mostrar/esconder camada por script (`show_layer`) | exige campo novo no save (versão 4); ver M2-38 |
| Hotspot poligonal, picking por alfa do PNG | retângulo basta no início; avaliar no M3 (hover) |
| Área caminhável a partir da arte (máscara PNG) | M14 |
| Pré-carga de texturas na troca de sala, fade | M9 |
| Atlas de texturas, tiles gigantes, *culling* avançado | L4 |
| Arrastar camadas/objetos no editor | M16 |

## 3. Decisões de design (D1–D11 aprovadas em 14/11/2026)

| # | Decisão | Motivo |
| --- | --- | --- |
| D1 | **Camada** (`[layer <id>]`) é só visual: imagem, posição, tamanho, `scroll_factor`, `plane = back\|front`. Não entra no picking, na colisão nem na profundidade. | Mantém o contrato "definição não guarda progresso"; interação fica nos objetos. |
| D2 | **Hotspot** (`[hotspot <id>]`) **é um `SceneObject`** com `hotspot = true` (sem clip, não desenha). Divide o espaço de IDs com os objetos. | `show_object`, `set_solid`, `walk_to`, regras, `SessionState` e save já funcionam por `roomId + objectId`; nada de catálogo novo. |
| D3 | Hotspot aceita `type = solid` + `collision` (parede invisível sobre a arte) e `baseline`. Não aceita `color`, `sprite.*`, `animation.*`. | Parede invisível é o uso mais comum depois do clique. |
| D4 | **`baseline`** é relativo ao topo de `bounds` (`depth() = bounds.y + baseline`); ausente = `bounds.h` (comportamento de hoje). Escrito no arquivo só quando definido. | Mover o objeto no editor leva a baseline junto; arquivos antigos salvam idênticos. |
| D5 | `interactionApproachPoint` de objeto não sólido passa a usar `depth()`, ou seja, a baseline. | Picking, desenho e ponto de chegada concordam sobre "onde o objeto pisa". |
| D6 | **Tamanho padrão da camada = tamanho da sala**; `size` e `position` explícitos para o resto. O corte do clip não pode usar `display_width/height/offset_*` (validação recusa). *Fechado na M2-05:* `size` é `0, 0` (= sala) ou tem os dois lados > 0, nunca um eixo só; camada sem `image.file` carrega e é aviso de arte (M2-10), como clip de objeto sem arquivo. | Independe de abrir o PNG no domínio; um fundo do tamanho da sala não precisa de chave nenhuma. |
| D7 | `scroll_factor = fx, fy`, padrão `1, 1`, intervalo `0 a 4` (maior que 1 = primeiro plano que passa mais rápido). Posição na tela = `position - camera * fator`. | Paralaxe sem estado: só aritmética pura, testável sem janela. |
| D8 | O fundo procedural (parede, chão, guias) **só desenha quando a sala não tem camada `back`**. | Salas antigas ficam idênticas; sala com arte não precisa de chave para desligar o placeholder. |
| D9 | Camadas têm IDs próprios (únicos entre camadas, `validIdentifier`). Erros de camada têm linha (`Subject::layer`). | Mesmo padrão do D12 do roadmap. |
| D10 | Camada **não** muda o save: nenhuma versão nova de `save.slot`. | Só definição; o estado vive nos objetos (D2). |
| D11 | Camada animada e `repeat_x` ficam como **opcionais** (M2-14, M2-15), depois do marco B. | Valem, mas não bloqueiam o resto. |

## 4. Formato alvo (esboço)

```ini
[room]
id = stage
room.width = 2560

# Fundo: sem chaves além do arquivo, cobre a sala inteira e anda com o mundo.
[layer ground]
plane = back
image.file = cenario/stage_ground.png

# Paralaxe: mais estreita que a sala, anda a 20 % da câmera.
# Cobre a tela se size.x >= 1280 + (largura_da_sala - 1280) * fator  ->  1536 <= 1600.
[layer sky]
plane = back
image.file = cenario/stage_sky.png
position = 0, 0
size = 1600, 720
scroll_factor = 0.2, 0

# Primeiro plano: desenha por cima de tudo, inclusive do player.
[layer foliage]
plane = front
image.file = cenario/stage_foliage.png
scroll_factor = 1.3, 1

# Objeto alto: o player passa atrás enquanto os pés estiverem acima de y = 240 + 296.
[object pillar]
bounds = 900,240,96,300
baseline = 296
sprite.file = cenario/stage_pillar.png

# Áreas invisíveis sobre a arte pintada.
[hotspot window]
bounds = 400,60,160,120

[hotspot invisible_wall]
bounds = 1500,300,64,200
type = solid
collision = 0,0,64,200
```

Ordem de desenho final: **fundo** (camadas `back` na ordem do arquivo, ou o placeholder se não há
nenhuma) → **objetos e player** por profundidade → camadas `front` na ordem do arquivo → fala e
menus. Regras de validação e mensagens ficam em `Room::validationIssue`.

## 5. Como trabalhar uma micro-tarefa

1. Abra a linha da tabela de `AGENTS.md` que cobre a mudança e leia "Depois confira".
2. Escreva primeiro o teste que falha (nomes em `TEST_CASE("testNome")`, `REQUIRE`, pasta própria por
   `tests/support/TempDirectory.hpp`); o caso tem de passar sozinho (`--test-case=`).
3. Implemente o mínimo. Respeite as camadas (`pointclick_layer_includes`): `game/` sem SDL de
   desenho, `graphics/` só lê `const Scene&`, diagnóstico só em `debug/`.
4. `cmake --build --preset debug && ctest --preset debug`, depois `--target format-check`.
   Antes de fechar uma fase, rode também `asan` e `store` (ver M2-37).
5. Marque a caixa aqui. Nada de commit automático: o fechamento de cada tarefa é seu para revisar.

**Delegação ao Argon** (ver `CLAUDE.md`): a coluna **Arg.** diz se a tarefa cabe. Só vale quando
toca 3+ arquivos ou é em lote **e** não decide formato nem catálogo. Formato `.room`, validação e
renderer ficam comigo; testes em lote, documentação e arte sintética podem ir.

## 6. Progresso

| Fase | Tarefas | Resultado | Feito |
| --- | --- | --- | --- |
| F0 Preparação | M2-01 a M2-03 | rede de segurança e `ObjectFields` | 3/3 |
| F1 Fundo pintado | M2-04 a M2-10 | **marco A:** um PNG de fundo aparece no lugar do placeholder | 7/7 |
| F2 Paralaxe e primeiro plano | M2-11 a M2-15 | **marco B:** camadas em movimento e à frente do player | 3/5 (M2-14 e M2-15 opcionais não feitas; ver `ROADMAP.md`, seção 5) |
| F3 Profundidade (`baseline`) | M2-16 a M2-19 | player passa atrás de objeto alto | 4/4 |
| F4 Hotspots | M2-20 a M2-25 | áreas invisíveis clicáveis e paredes invisíveis | 6/6 |
| F5 Ferramentas | M2-26 a M2-28 | editor/`--exec`/`--check` enxergam tudo | 3/3 |
| F6 Playground | M2-29 a M2-33 | **marco C:** sala `stage` jogável e testada | 5/5 |
| F7 Documentação e fechamento | M2-34 a M2-38 | docs, fuzz, verificação completa | 5/5 |

---

## 7. Tarefas

### F0 — Preparação

- [x] **M2-01 · S · Arg. não — Rascunho do formato no `GAME_DESIGN.md`.**
  Seção "Camadas, hotspots e profundidade" com o esboço da seção 4 e a lista de chaves, marcada
  "em implementação". **Toca:** `docs/GAME_DESIGN.md`. **Pronto quando:** as decisões D1–D11 estão
  contestadas ou aceitas por você; a seção vira a especificação que as tarefas seguintes cumprem.
- [x] **M2-02 · M · Arg. sim — Testes de caracterização do que vai mudar.**
  Trava o comportamento de hoje antes de mexer: (a) um frame headless de uma sala sem camadas
  (pixel do centro da parede e do chão, linha de guia); (b) ordem de desenho e de picking de dois
  objetos sobrepostos e do player; (c) `interactionApproachPoint` de objeto não sólido. **Toca:**
  `tests/SpriteTests.cpp`, `tests/GameTests.cpp`. **Pronto quando:** os testes passam **antes** de
  qualquer mudança de `src/` e são o critério de "salas antigas não mudaram" das fases seguintes.
  Conferir antes o que `testGameFrameHasNoDebugDrawing` já cobre, para não duplicar.
- [x] **M2-03 · M · Arg. não — `ObjectFields`: tabela de campos escalares do objeto.**
  Refatoração que **não muda comportamento**: tira da cadeia de `if` de `RoomFiles::load` e do
  `RoomFiles::save` as chaves `bounds`, `collision`, `color`, `type` e `animation.initial`, em
  uma tabela `{chave, ler(valor, objeto), escrever(out, objeto)}` em `src/content/ObjectFields.*`
  (os campos de sprite continuam em `SpriteFields`). É o que evita que `baseline` e `hotspot`
  virem mais um `if` espalhado (roadmap 2.1, "campo novo de objeto"). **Pronto quando:**
  `RoomFiles::load` + `save` de **cada** sala de `assets/rooms` relê igual (`Room` igual) e o
  arquivo gravado é byte a byte igual ao de antes da refatoração; erros de linha iguais. **Teste:**
  `testObjectFieldsRoundTripAssets` em `tests/EditorTests.cpp`. **Corte de segurança:** se passar
  de um dia, abandone a tabela e adicione `baseline` como um `if` (M2-17); anote aqui.

### F1 — Fundo pintado (marco A)

- [x] **M2-04 · M · Arg. não — Modelo `RoomLayer` e a aritmética pura.**
  `src/game/RoomLayer.hpp/.cpp`: `enum class LayerPlane { back, front }`, `struct RoomLayer { id,
  plane, SpriteClip image, SDL_FPoint position, SDL_FPoint size, SDL_FPoint scrollFactor }`;
  `Room::layers` e `Room::findLayer(id)`; função pura `layerRect(layer, room, cameraOffset)`
  (tamanho zero = tamanho da sala, D6; `position - camera * fator`, D7) e
  `layerCoversViewport(layer, room)`. Acrescentar `RoomLayer` à lista de definições em
  `cmake/CheckLayerIncludes.cmake`. **Pronto quando:** compila, sem SDL de desenho em `game/`.
  **Teste:** `testLayerRect` (fator 0, 0,5 e 1; câmera em 0 e no máximo; tamanho padrão),
  `testLayerCoversViewport` (a conta do exemplo: 1600 cobre, 1500 não) em `tests/GameTests.cpp`.
- [x] **M2-05 · M · Arg. não — Validação das camadas.**
  `Room::validationIssue`: ID válido e único entre camadas; `size` e `scroll_factor` finitos e
  positivos / em `0..4`; `position` finita; clip passa em `SpriteClip::validationError`; clip sem
  `display_width/height/offset_*` (D6); camada sem `image.file` é aviso de arte, não erro (igual
  clip sem arquivo hoje). Novo `RoomValidationIssue::Subject::layer`. **Pronto quando:** cada regra
  tem mensagem própria e `field` ("image.file", "size", "scroll_factor"...). **Teste:**
  `testLayerValidation` em `tests/EditorTests.cpp`, um caso por regra.
- [x] **M2-06 · M · Arg. não — Leitura e gravação de `[layer]` no `.room`.**
  `RoomFiles::load`: cabeçalho `[layer <id>]`, chaves `plane`, `position`, `size`,
  `scroll_factor` e `image.*` (reaproveita `SpriteFields::parse` com o prefixo); `layerLines`
  para o número de linha (`Linha N:`), ID repetido recusado no cabeçalho, chave repetida e chave
  desconhecida como nos objetos. `RoomFiles::save` grava as camadas **depois dos spawns e antes
  dos objetos**, só com as chaves fora do padrão. **Pronto quando:** erros têm linha e o `save`
  relê igual. **Teste:** `testRoomLayerFiles` em `tests/EditorTests.cpp` (round-trip, linha de cada
  erro, `scroll_factor` com vírgula, `plane` inválido).
- [x] **M2-07 · S · Arg. sim — Salas antigas continuam idênticas.**
  Prova do D10/D8 no formato: `load` + `save` de todas as salas de `assets/rooms` não acrescenta
  nenhuma chave de camada; o `.room` regravado é igual ao que a M2-03 gravava. **Teste:**
  estender `testObjectFieldsRoundTripAssets` (ou `testRoomLayerFiles`) com "nenhum `[layer`" no
  texto. Feito como caso próprio, `testRoomsWithoutLayersSaveUnchanged` (`tests/EditorTests.cpp`),
  que compara com o `.room` original e não com os goldens da M2-03. **Pronto quando:** passa também sem a M2-03 (compara com o texto original).
- [x] **M2-08 · M · Arg. não — `LayerRenderer` e o fundo condicional.**
  `src/graphics/LayerRenderer.hpp/.cpp`: `draw(renderer, sprites, room, plane, cameraOffset)` com
  `layerRect` + `SpriteLibrary::draw`. `SceneRenderer::draw`: se `room.layers` tem alguma `back`,
  desenha só as camadas; senão chama `RoomBackdropRenderer::draw` (D8). Objetos e player depois,
  sem mudança. **Pronto quando:** uma sala de teste com uma camada `back` mostra o PNG. **Teste:**
  M2-09. Feito com `hasLayers(room, plane)` em `game/RoomLayer` (servirá ao `ArtCheck` da M2-10);
  prova mínima em `testBackLayerReplacesBackdrop` (`tests/SpriteTests.cpp`) e `testHasLayers`
  (`tests/GameTests.cpp`). Camadas `front` ainda não são desenhadas (M2-12).
- [x] **M2-09 · M · Arg. sim — Testes de frame do fundo.**
  Frame headless (renderer de software, como `testGameFrameHasNoDebugDrawing`): (a) sala sem
  camadas = pixels da M2-02; (b) com camada `back` o pixel onde o placeholder tinha parede/chão/
  guia é a cor do PNG; (c) PNG ausente = quadriculado roxo, a sala carrega e roda (`testRoomWithMissingArtStillRuns`
  ganha o caso); (d) uma camada que cobre só metade deixa o resto do fundo limpo (cor de limpeza do
  `Renderer`, não o placeholder). PNGs gerados em `TempDirectory` por `writeSheetPng`. **Toca:**
  `tests/SpriteTests.cpp`. Feito: (a) é o `testBackdropPixelsWithoutLayers` da M2-02, sem
  alteração; (b), (d) e "só `front` mantém o fundo procedural" em `testBackLayerReplacesBackdrop`
  (cada camada corta um quadro da folha); (c) em `testRoomWithMissingArtStillRuns`, com a camada
  lida de um `.room` copiado do fixture para um `TempDirectory` (o fixture não mudou, então o
  `pointclick_check_missing_art` e a contagem de avisos seguem para a M2-10).
- [x] **M2-10 · M · Arg. não — `ArtCheck` e `--check` para camadas.**
  `ArtCheck::warnings` confere o clip de cada camada (PNG ausente, ilegível, corte que não cabe,
  clip sem arquivo; dono = ID da camada) e **avisa quando a camada não cobre a tela em todas as
  posições da câmera** (`layerCoversViewport`, mensagem com o tamanho mínimo). Continua sendo
  `aviso:` e sai 0. **Toca:** `src/content/ArtCheck.cpp`, `tests/fixtures/missing_art`.
  **Teste:** `testArtWarnings` (camadas) em `tests/SpriteTests.cpp`, `testCheckWarnsAboutMissingArt`
  em `tests/CommandLineTests.cpp`. **Marco A:** abrir o jogo com uma sala de teste e ver o fundo.
  Feito: cada camada passa pelo mesmo `checkClip` dos clips, como `<camada>.image`, na ordem do
  arquivo (player → camadas → objetos → fontes). **Regra de cobertura:** um aviso por sala, só
  quando ela tem camada `back` e **nenhuma** `back` passa em `layerCoversViewport` (aí parte da
  tela mostra a cor de limpeza, M2-09 (d)); `front` nunca avisa, e uma faixa `back` parcial não
  avisa se outra `back` cobre a tela. O aviso cita a primeira `back` (`file` =
  `sprites/<arquivo>` ou `sprites`) e o mínimo em `0, 0` de `layerCoverSize` (`game/RoomLayer`,
  `World + max(sala - World, 0) × fator`; concorda com `layerCoversViewport` em
  `testLayerCoversViewport`). O fixture `missing_art` ganhou `[layer painted]` (PNG ausente, do
  tamanho da sala): 3 avisos de sala, e o caso (c) da M2-09 lê o fixture direto. O aviso de PNG
  de camada acima de 4096 px (tabela de riscos) ainda não foi feito.

### F2 — Paralaxe e primeiro plano (marco B)

- [x] **M2-11 · S · Arg. sim — Teste de paralaxe em frame.**
  Câmera deslocada 400 px: camada fator 1 anda 400, fator 0,5 anda 200, fator 0 fica parada;
  pixel de uma marca no PNG confere a posição. Interpolação (`alpha` 0 e 1) usa o mesmo
  `interpolatedPosition` do mundo. **Toca:** `tests/SpriteTests.cpp`.
  Feito em `testLayerParallaxPixels`: três faixas `back` de `mark.png` (64×32, gerado no teste,
  marca branca na coluna 20, desenhada 1:1 e `pixelated`), na mesma x da sala e em linhas
  separadas. Câmera 0 → as três marcas na coluna 620; câmera 400 → 220, 420 e 620. No meio de um
  passo (o player anda, a câmera vem atrás: anterior 400, atual ≥ 408) as marcas com `alpha` 0,
  0,5 e 1 ficam a ±1 px de `posição - interpolatedPosition(alpha) × fator`. A conta do
  `LayerRenderer` estava certa; nada mudou em `src/`.
- [x] **M2-12 · M · Arg. não — Plano `front` por cima do player.**
  `SceneRenderer`: camadas `front` depois do laço de objetos e player. **Teste:** pixel sobre o
  player é o da camada `front`; sob a camada `back` o player aparece. **Pronto quando:** a ordem
  fundo → objetos/player → front vale com o player andando.
  Feito: uma chamada `LayerRenderer::draw(..., LayerPlane::front, ...)` no fim de
  `SceneRenderer::draw` (fala e menus continuam depois, em `Renderer::render`). Prova em
  `testFrontLayerOverPlayer`: `back` do tamanho da sala (vermelho) e uma faixa `front` (amarelo)
  que corta o topo do player (quadriculado, sem PNG); em dois pontos de uma caminhada, o ladrilho
  roxo do topo do player sai amarelo, abaixo da faixa o player aparece sobre o vermelho.
- [x] **M2-13 · S · Arg. não — *Culling* simples de camada.**
  `LayerRenderer` pula camada cujo retângulo na tela não cruza a viewport (`SDL_HasRectIntersectionFloat`
  ou conta própria). **Teste:** `layerRect` fora da tela não chama o desenho (contador via sala com
  PNG ausente: nenhum quadriculado quando fora). **Pronto quando:** nenhum desvio visual.
  Feito com conta própria, `World::intersectsViewport(rect)` em `game/World.hpp` (ao lado de
  `containsViewportPoint`; estrita: encostar na borda não conta, porque não desenha nenhum
  pixel), aplicada ao `layerRect` já deslocado pela câmera. Teste puro das bordas em
  `testIntersectsViewport` (`tests/GameTests.cpp`); em frame, `testLayerCulling`
  (`tests/SpriteTests.cpp`) chama o `LayerRenderer` com uma `SpriteLibrary` própria e usa
  `cachedImageCount()` como contador (desenhar um PNG ausente também o pede ao cache): camadas
  fora da tela nos quatro lados, uma encostada na borda direita e uma `front` não pedem arquivo
  nem pintam quadriculado; uma que cruza a borda direita desenha; com a câmera em 400, as que
  entram na tela passam a desenhar. Os testes de frame anteriores seguem iguais.
- [ ] **M2-14 · M · Arg. não — (opcional) Camada animada.**
  Relógio de sala determinístico em `Scene` (`roomTime`, zera em `apply` com `resetPlayer`, soma
  em `tick`); `LayerRenderer` passa o tempo ao `SpriteLibrary::draw`; clip com `frames`/`fps`.
  **Teste:** dois instantes diferentes dão quadros diferentes; o relógio não entra no save.
  Decidir **depois do marco B** se vale agora.
- [ ] **M2-15 · M · Arg. não — (opcional) `repeat_x` para céus e chãos infinitos.**
  Chave `repeat_x = 0|1`: desenha a imagem lado a lado cobrindo a viewport (módulo da largura).
  Validação: só com `size.x > 0`. **Teste:** pixel em duas posições separadas por `size.x` é igual.
  Só faz sentido com paralaxe; pode ficar para depois do M3.

### F3 — Profundidade (`baseline`)

- [x] **M2-16 · S · Arg. não — Campo e validação.**
  `SceneObject::baseline` (`std::optional<float>`); `depth()` = `bounds.y + baseline.value_or(bounds.h)`.
  `Room::validationIssue`: `0 <= baseline <= bounds.h`, campo "baseline". **Teste:**
  `testObjectBaselineValidation` em `tests/EditorTests.cpp`.
  Feito: membro no fim da struct, com `{}` explícito (sem ele o Clang dá
  `-Wmissing-field-initializers` em toda inicialização agregada que para em `initialAnimation`).
  Conferida logo depois de `bounds` (limites inclusivos; o erro de `bounds` tem prioridade e não
  há comparação com NaN), mensagem `"Baseline fora de 0 a altura do objeto: <id>"`, campo
  `baseline`. `testObjectBaselineValidation` cobre ausente/0/meio/`bounds.h`, `-0.1`,
  `bounds.h + 0.1`, NaN e ±inf, a prioridade de `bounds` e a troca de ordem de dois objetos
  sobrepostos por `depth()`. Para a M2-17/M2-26: o comando `size` do editor pode deixar `bounds.h`
  menor que a baseline e invalidar a sala.
- [x] **M2-17 · S · Arg. não — Chave `baseline` no `.room`.**
  Leitura, gravação só quando definida (arquivos antigos salvam iguais), erro com linha. Se a
  M2-03 foi feita, é uma entrada na tabela do `ObjectFields`; senão, um `if`. **Teste:**
  `testObjectBaselineFiles` (round-trip, valor fora da faixa com `Linha N:`).
  Feito: uma entrada em `kFields` (`src/content/ObjectFields.cpp`) logo depois de `collision` e
  antes de `animation.initial` (é a ordem do arquivo gravado); lê um número finito por
  `RoomFieldValues::numbers`, grava por `TextFormat::number` e é omitida sem valor. A faixa fica
  com `Room::validationIssue`, e a tradução para a linha da chave já funcionava sem mudança em
  `RoomFiles`. `testObjectBaselineFiles` cobre round-trip de 0/90/`bounds.h`/12.5 (texto com a
  chave na posição certa), ausente sem chave no texto, `-0.5`/`bounds.h + 0.5` com a linha da
  chave, valor ilegível (`abc`, `1,2`, `nan`, `inf`, vazio) e a chave fora de `[object]`;
  `requireSameRoom` passou a comparar `baseline`. Goldens de `object_fields` sem mudança.
- [x] **M2-18 · M · Arg. não — Picking e ponto de chegada concordam com a baseline.**
  `pickInteractiveObject` já usa `depth()`; conferir e provar. `interactionApproachPoint` de objeto
  não sólido passa a usar `depth()` (D5). **Teste (`tests/GameTests.cpp`):** dois objetos
  sobrepostos com baselines invertidas escolhem o da frente; objeto com baseline curta tem ponto de
  chegada acima do pé de `bounds`; sala sem baseline com os mesmos números da M2-02.
  Feito: a única mudança de código é o ramo não sólido de `interactionApproachPoint`
  (`{bounds.x + bounds.w/2, depth()}`, ainda por `clampDestination`); o ramo sólido não mudou. O
  picking só foi provado (já ordenava por `depth()`). Conferidos sem mudança: `isWithinInteractionReach`
  herda o ponto novo, inclusive no ramo "decorativo sobre superfície sólida", que testa a chegada
  dentro da mesa acolchoada; `Scene::approach` e `Scene::walkToObject` chamam
  `interactionApproachPoint`; nenhum outro uso de `bounds.y + bounds.h` em `src/game` é pé de
  objeto (`Room::validationIssue` é limite da sala). `testBaselinePickingAndApproach` cobre a
  inversão por baseline, empate, oculto/sem regra, chegada com 0/meio/`bounds.h`, sólido com
  baseline, `clampDestination`, `setObjectSolid` alternando os ramos, os números da M2-02 sem
  baseline (e com `baseline = bounds.h`) e o alcance a partir do ponto novo e do antigo. Os testes
  da M2-02 passam sem alteração.
- [x] **M2-19 · M · Arg. sim — Frame: player atrás e na frente.**
  Player com `feet.y` acima da baseline do objeto aparece **atrás** (pixel do objeto sobre o
  player); abaixo, **na frente**. Empate mantém a regra do `stable_sort`. **Toca:**
  `tests/SpriteTests.cpp`.
  Feito sem delegar (um arquivo só) e sem mudança de código: `SceneRenderer` já ordenava por
  `depth()`. `testBaselineDrawOrderPixels` desenha um pilar sem clip (pé de `bounds` em 550,
  baseline em 400) e conta os pixels do player visíveis dentro dele: pés em 380 → nenhum (atrás);
  em 400 (empate) → player por cima, porque entra por último no `stable_sort`; em 450 → na frente;
  e, sem a baseline, os mesmos pés em 450 voltam a ficar atrás (a mutação que tira a baseline do
  `depth()` falha o teste).

### F4 — Hotspots

- [x] **M2-20 · M · Arg. não — Modelo, validação e `[hotspot]` no `.room`.**
  `SceneObject::hotspot`; `RoomFiles::load` aceita `[hotspot <id>]` (mesmo espaço de IDs dos
  objetos, `objectLines` compartilhado, chaves `bounds`, `type`, `collision`, `baseline`); chave de
  arte (`color`, `sprite.*`, `animation.*`) é erro com linha; `Room::validationIssue` recusa
  hotspot com animações. `save` escreve `[hotspot id]` quando `hotspot` e não tem clips.
  **Teste:** `testHotspotFiles` em `tests/EditorTests.cpp` (round-trip, ID repetido entre
  `[object]` e `[hotspot]`, chave de arte recusada com a linha).
  Feito: `SceneObject::hotspot` no fim da struct (`false`). `RoomFiles::load` trata
  `[hotspot <id>]` no mesmo ramo do `[object]` (mesmos `objectLines`, mesma seção `object.<id>`
  para achar a linha da chave) e só liga `hotspot`; `color`, `sprite.*` e `animation.*`
  (inclusive `animation.initial`) são recusadas na própria linha com
  `"Hotspot nao aceita arte: <chave>"` (`ObjectFields::isArtKey`). `Room::validationIssue` recusa
  hotspot com clips (`"Hotspot nao tem animacao: <id>"`, linha do cabeçalho), o que impede o `save`
  de gravá-lo. `ObjectFields::write` pula as chaves de arte num hotspot: o bloco salvo tem
  `bounds`, `type`, `collision` e, se definida, `baseline`. A cor de um hotspot é a padrão do
  loader e não vai para o arquivo. `requireSameRoom` passou a comparar `hotspot`. O placeholder cinza
  que o hotspot ainda desenhava sumiu na M2-21.
- [x] **M2-21 · S · Arg. não — Render ignora hotspot.**
  `SceneRenderer`/`EntityRenderer::drawObject`: hotspot não entra na lista de desenho. **Teste:**
  `testHotspotDrawsNothing` (frame: nenhum pixel do placeholder, nem contorno, em cima do hotspot).
  **Pronto quando:** `testGameFrameHasNoDebugDrawing` continua passando.
  Feito em duas guardas: `SceneRenderer` pula o hotspot antes de montar a lista (não entra na
  ordenação por `depth()` nem consulta `objectAnimation`) e `EntityRenderer::drawObject` volta
  cedo para `object.hotspot`, protegendo uma chamada direta. `testHotspotDrawsNothing`
  (`tests/SpriteTests.cpp`) compara o frame inteiro de uma sala com dois hotspots (uma janela e uma
  parede sólida com baseline mais funda que os pés do player, que o cobriria) com o da sala vazia:
  zero pixels diferentes; os mesmos retângulos como objetos mudam o frame (o teste os enxerga); e a
  chamada direta de `drawObject` não pinta nem o miolo nem o contorno. Mutações conferidas: sem a
  guarda do `EntityRenderer` falha a chamada direta; sem as duas falha também o frame.
- [x] **M2-22 · M · Arg. sim — Comportamento de jogo do hotspot.**
  `Scene::pick`, `walk_to`, `show_object`/`hide_object`, `set_solid`, regras e `[use_item item
  hotspot]` funcionam; hotspot `solid` bloqueia a rota; oculto não é escolhido. **Teste
  (`tests/GameTests.cpp`):** clicar no hotspot dispara a regra; `hide_object` o remove do picking;
  parede invisível desvia o caminho; `set_animation` num hotspot recusa com mensagem clara.
  Feito sem delegar (toca o catálogo de ações). Picking, regras, `use_item`, `walk_to`,
  `hide_object`/`show_object` e `set_solid` já funcionavam por serem `SceneObject` (D2): só foram
  provados. A mudança de código são as recusas de animação: `Room::hotspotAnimationError`
  (`"Hotspot nao tem animacao: <id>"`) é a mensagem única de `Room::validationIssue`, do
  `validateObjectAnimation` (`play_animation`/`set_animation`, conferido **antes** do
  `findAnimation`, que daria `"Animacao desconhecida ..."`) e do `ObjectAnimations::play` (o
  `anim` do editor e `Game::playObjectAnimation`). `wait_animation` ganhou `validate`: num hotspot
  ela sempre voltaria na hora (no-op silencioso), então é recusada também; num objeto comum sem
  clips continua aceita, para não quebrar regras existentes. `testHotspotGameplay` cobre: picking
  (o hotspot sem regra não é escolhido, como qualquer objeto), clique que anda e dispara `say` +
  `set_flag`, travessia que passa por baixo da parede sem pisar na base, `walk_to` que para ao
  alcance da parede (`isWithinInteractionReach`), `set_solid` 0/1, `use_item` com e sem o item,
  `hide_object` tirando do picking e do `use_item`, hotspot sólido oculto liberando o chão, as três
  ações de animação recusadas no `setInteractions` e o `playObjectAnimation` direto.
- [x] **M2-23 · M · Arg. não — `show hotspots` no editor.**
  `DebugViews` ganha `hotspots`; uma entrada em `kViewSwitches` (`show hotspots 0|1`) e o desenho
  (contorno + ID, e a cor diferente para oculto) em `src/debug/DebugOverlay.cpp`, **nunca** em
  `graphics/`. Sem o editor ativo e na build de loja, nada é desenhado. **Teste:**
  `testHotspotView` em `tests/EditorTests.cpp` (`help`, valores, quadro com e sem a visão) e
  `testGameFrameHasNoDebugDrawing` com um hotspot na sala.
  Feito: `DebugViews::hotspots` (ligada por padrão, como as outras) e `drawHotspots` em
  `DebugOverlay.cpp`: contorno e ID em ciano (`96, 220, 230`); oculto em tom apagado
  (`90, 130, 140`) com `(oculto)`. O laço que já desenhava a base de colisão e o ID de todo objeto
  deixou de rotular o hotspot (o ID sai só da visão, nunca duas vezes) e continua desenhando a base
  do hotspot sólido com a visão ligada ou não. A visão desenha antes das bases, para a base que
  divide borda com o contorno ficar por cima. A descrição do `show` continua texto fixo (o
  catálogo é `constexpr`), agora travada por um `static_assert` que exige o nome de toda entrada de
  `kViewSwitches` nela; o `Use: show ...` já saía da tabela (os três asserts antigos passaram a
  `route|diagnostics|hint|hotspots`). `testHotspotView` cobre editor fechado, padrão ligado,
  `help show`, contorno e ID com a visão ligada e sem o rótulo amarelo por cima, `show hotspots 0`
  mantendo a base, borda compartilhada e hotspot oculto. `testGameFrameHasNoDebugDrawing` ganhou
  um hotspot sólido e as cores da visão (e a do rótulo/base) na lista proibida. Mutações conferidas:
  rótulo duplicado falha o teste; descrição sem `hotspots` não compila. Build `store` 13/13, sem
  símbolo nem texto da visão no binário.
- [x] **M2-24 · S · Arg. sim — `--check` sem regra órfã.**
  Aviso `aviso:` quando um hotspot não tem **nenhuma** regra na sala (pronto para o designer
  esquecer o `.rules`); o objeto comum sem regra continua sem aviso. **Toca:**
  `src/content/ContentCheck.cpp`. **Teste:** `tests/CommandLineTests.cpp`, fixture nova.
  Feito sem delegar, com três decisões. (1) Hotspot `type = solid` sem regra **não** avisa: é a
  parede invisível do D3, e avisar faria toda parede puramente geométrica sujar o `--check` (e
  falhar `pointclick_check_assets_no_warnings` quando a `stage` existir). (2) Só conta regra que
  cita o ID do hotspot: `RoomInteractions::hasRulesForObject` aceita curinga, e um
  `[use_item * *]` (como o de `items.rules`) esconderia o esquecimento; o picking continua usando
  `hasRulesForObject`. (3) Bug latente corrigido: `checkContent` deduplicava todos os avisos entre
  salas pelo texto, pensado para a arte do player; uma camada `sky` curta com o mesmo arquivo em
  duas salas (ou um corte, ou um PNG de objeto) só saía na primeira. `ArtWarning::shared` (fora
  do `operator==`) marca o que é compartilhado (clips de `player`, fontes): só isso continua
  deduplicado; o resto sai em cada sala, e o aviso de hotspot também. Mensagem:
  `aviso: <sala>.room: Hotspot <id> sem regra propria em <sala>.rules`. Fixture
  `tests/fixtures/hotspot_rules/rooms` (duas salas: hotspot sem regra, sólido, com regra própria,
  só com curingas, objeto comum, camada curta repetida, `player.png` ausente nas duas);
  `testCheckWarnsAboutHotspotsWithoutRules` confere a lista exata, e os `ctest`
  `pointclick_check_hotspot_rules` (sai com 0) e `_report` (texto do `gallery.room`).
- [x] **M2-25 · S · Arg. não — Mensagens de erro de hotspot no `--check`.**
  Percorrer `--check` com salas quebradas de propósito (hotspot sem `bounds`, `solid` sem
  `collision`, `baseline` negativa) e ajustar os textos. **Teste:** `tests/fixtures/broken_rooms`
  ganha os casos; `pointclick_check_broken_rooms` continua falhando de propósito.
  Feito. Antes, um hotspot quebrado falava de objeto e apontava o cabeçalho: sem `bounds`
  ("Objeto fora da sala"), sólido sem `collision` ("Base de colisao invalida") e `baseline`
  negativa ("... altura do objeto"). Agora, só para hotspot (as mensagens de `[object]` não
  mudaram, os testes as travam): `RoomFiles::load` dá `"Hotspot sem bounds: <id>"` no cabeçalho
  quando falta a chave (como o `Spawn sem feet`); `Room::validationIssue` diz `"Hotspot fora da
  sala"`, `"Baseline fora de 0 a altura do hotspot"`, `"Hotspot solido sem collision"` na linha do
  `type = solid` e `"Base de colisao invalida do hotspot"` na linha da `collision` dada e errada.
  `tests/fixtures/broken_rooms` ganhou `hotspot_no_bounds`, `hotspot_solid_wall` e
  `hotspot_baseline` (cada arquivo diz no comentário a linha esperada; clips do player na própria
  sala, a pasta não tem `actors/`); `testCheckBrokenRooms` (`tests/CommandLineTests.cpp`) confere
  arquivo, linha e texto dos quatro; `testHotspotFiles` ganhou os casos de largura zero, sem
  `bounds`, `baseline` negativa e `collision` errada. `pointclick_check_broken_rooms` continua
  falhando de propósito.

### F5 — Ferramentas

- [x] **M2-26 · M · Arg. sim — `save`/`reload`/`undo` do editor com camadas e hotspots.**
  `save` do editor grava `[layer]`, `[hotspot]` e `baseline`; `reload` recarrega o PNG da camada
  (o recarregador de arte limpa o `SpriteLibrary`); `undo`/`reset` restauram a sala inteira.
  **Teste:** `tests/EditorTests.cpp`, um caso por comando.
  Feito sem delegar e sem mudança de código: `save` passa por `RoomFiles::save` (camadas, hotspots
  e baseline desde a M2-07/M2-17/M2-20), `CommandConsole::commit` guarda a `Room` inteira para o
  `undo`/`reset`, e o recarregador da `Application` é `Renderer::invalidateTextures`, que limpa o
  `SpriteLibrary` todo, camadas inclusive. `testEditorLayersAndHotspots` prova: `save` com
  `[layer]`, `[hotspot]` e `baseline` que relê a mesma sala (com o id do arquivo); `undo` da
  edição de um hotspot e de um `load` de sala sem camada nem hotspot; `reset` igual à sala que o
  editor encontrou; `reload` trocando a cor desenhada de uma camada cujo PNG mudou no disco (antes
  dele, a textura antiga continua). Os dois limites do editor também: `size` abaixo da baseline é
  recusado com `"Baseline fora de 0 a altura do objeto"` (o `size` não mexe na baseline e não há
  comando `baseline`; na própria altura passa), e `solid <hotspot> 1` com `collision` zerada é
  recusado com `"Hotspot solido sem collision"` (M2-25); com `base` antes, passa.
- [x] **M2-27 · M · Arg. não — (opcional) `show layers` e comando `layers`.**
  Visão que contorna cada camada com ID e fator na posição em que ela está sendo desenhada;
  comando `layers` lista id, plano, fator e tamanho. Um catálogo, duas entradas em `kCommands`/
  `kViewSwitches`. **Teste:** `testCommandCatalogHelp` cobre `help`; um caso por comando.
  Feito. `layers` (uma entrada em `kCommands`): uma linha por camada na ordem do arquivo,
  `<id>: <plano>, fator fx,fy, LxA [(sala)] em x,y` (tamanho desenhado, o da sala quando omitido;
  `TextFormat::number`), `Sala sem camadas` sem nenhuma, `Use: layers` com argumento.
  `show layers` (`DebugViews::layers` + `kViewSwitches`, descrição do `show` atualizada, travada
  pelo `static_assert` da M2-23): `drawLayers` em `DebugOverlay.cpp` contorna cada camada em
  `layerRect` (paralaxe incluída; fora da tela é pulada), `back` em lilás e `front` em laranja,
  com `<id> <plano> x<fator>` no canto visível. **Desligada por padrão**, ao contrário das outras:
  uma camada do tamanho da sala contorna a tela inteira. `testLayersCommandAndView` cobre o texto
  exato, uso, sala sem camadas, a visão desligada por padrão e com o editor fechado, o contorno
  de `back` e `front` na posição certa com a câmera em 0 e depois de rolar (a borda da `sky`
  anda a metade da câmera); `testCommandCatalogHelp` passou a 23 comandos;
  `testGameFrameHasNoDebugDrawing` proíbe as duas cores. Build `store` 15/15, sem texto da
  visão nem do comando no binário.
  Revisão: os rótulos de camadas que dividem o canto visível (toda camada em `position = 0, 0`,
  como na `stage`) caíam todos em 4, 4, uns sobre os outros e colados no painel técnico
  (`DiagnosticsOverlay`, 12, 12 a 456, 236, ligado por padrão). Agora empilham uma linha (12 px)
  por camada, na ordem do arquivo, e, com o painel ligado, um canto que ele cobriria desce para
  logo abaixo dele (o retângulo virou `DiagnosticsOverlay::kPanelRect`). `testLayerLabelsStack`
  (quatro camadas em 0, 0) confere as quatro linhas, a cor de cada uma, o espaço entre elas e
  nada dentro do painel, com o painel ligado e desligado; sem empilhar ou sem desviar do painel
  ele falha. E `testGameFrameHasNoDebugDrawing` não tinha camada na sala: ganhou uma faixa
  `front` sem PNG (o quadriculado prova que ela foi desenhada) longe dos pontos amostrados; só
  `front`, porque uma `back` trocaria a parede procedural que o teste confere (D8).
- [x] **M2-28 · S · Arg. sim — `--exec` com camadas.**
  `--exec "layers" --exec state` roda num jogo novo e imprime a lista; `ctest`
  `pointclick_exec_*` ganha um caso com a sala `stage` (depois da M2-30). **Toca:**
  `CMakeLists.txt`, `tests/CommandLineTests.cpp`.
  Feito sem a `stage` (ainda não existe), com fixture própria `tests/fixtures/exec_layers/rooms`:
  `first.room` com três camadas (fundo do tamanho da sala, paralaxe, `front`) e um `[spawn east]`,
  e `plain.room` sem camada; sem `sprites/` nem `actors/`, porque o `--exec` não abre PNG. Não
  reaproveitei `missing_art`, que é a fixture dos avisos de arte. Nenhuma mudança de código: o
  `printOutput` do `CommandScript` já quebra a saída do `layers` por linha. `testExecListsLayers`
  (`#if POINTCLICK_TOOLS`, como os outros de `--exec`) confere a saída inteira, na ordem: as três
  camadas antes do `> state`, `Sala sem camadas` depois de `goto plain`, a lista de volta depois de
  `goto first east`, `Use: layers` com argumento e o código 1 dessa falha proposital. No `ctest`,
  dentro de `if(POINTCLICK_ENABLE_TOOLS)` e no padrão dos outros: `pointclick_exec_layers` (sai com
  0) e `pointclick_exec_layers_report` (regex com as três camadas em ordem seguidas de `> state`;
  conferido que outra ordem não casa). Build `store` 15/15, sem nenhum teste de `--exec`.
  **Fica para a M2-30:** o par `pointclick_exec_*` contra `assets/rooms --room stage` (feito lá,
  junto com a correção do `0\.5` deste regex, que casava com qualquer caractere).

### F6 — Playground e percurso (marco C)

- [x] **M2-29 · M · Arg. sim — Arte sintética do `stage`.**
  `scripts/make_playground_art.py` gera `assets/sprites/cenario/stage_*.png` (céu em degradê, colinas,
  chão com marcas a cada 128 unidades para ver o deslocamento, folhagem, pilar): Python puro, os
  mesmos bytes em qualquer máquina; `--check` compara com o disco (o `ctest`
  `pointclick_playground_art` já roda isso). Atualizar `assets/sprites/README.md`. **Pronto
  quando:** `--check` passa e o tamanho **desenhado** de cada camada (o `size`, não o do PNG) é
  coerente com a sala: 2560×720 no chão e na folhagem, 1600×720 no céu, 1920×720 nas colinas.
  Feito em 08/12/2026. **Tamanho no Git:** o encoder grava blocos deflate sem compressão (os bytes
  não dependem da versão do zlib), e quatro camadas RGBA de 2560×720 dariam cerca de 25 MB. Ficou a
  saída (a): **PNG indexado pequeno, ampliado pelo `size` da camada**, 1 pixel do PNG = 4 unidades
  da sala, vizinho mais próximo pelo `image.pixelated = 1` padrão; 4 bits por pixel (paleta de até
  16 cores, `tRNS` só na entrada transparente, paleta ordenada e não pela ordem de desenho). A
  comparação continua byte a byte e os cinco arquivos somam 197 KB (céu 400×180 = 36 KB, colinas
  480×180 = 43 KB, chão e folhagem 640×180 = 58 KB cada, pilar 24×75 = 1 KB). A (b),
  `zlib.compress` com o `--check` comparando pixels, trocaria a prova de bytes por uma de conteúdo
  sem ganho que importe. Escala 4 e não 8 (que daria cerca de 50 KB): os números do esboço da
  seção 4 (janela em `400,60`, parede em `1500,300`) caem na grade de 4 e não na de 8.
  **Carregador:** o `SDL_LoadPNG` do SDL 3.4.20 (stb) lê paleta de 4 e de 8 bits com `tRNS` nos
  renderers software, metal, gpu e opengl (conferido com um programa à parte): a entrada só
  transparente vira colorkey e a textura sobe para ARGB8888, paleta opaca vira textura INDEX8,
  alfa parcial mistura, e a filtragem linear (`image.pixelated = 0`) também funciona.
  `testIndexedStageArt` (`tests/SpriteTests.cpp`) fixa isso com os cinco arquivos reais desenhados
  no tamanho da sala, sobre um fundo que não é o preto da entrada transparente; regravar os PNGs
  sem `tRNS` o faz falhar. **Marcas:** marcas iguais a cada 128 não bastam para a M2-32, porque a
  câmera anda até 1280 e céu (0,2), colinas (0,5) e chão (1) deslocam 256, 640 e 1280, todos
  múltiplos de 128: o primeiro e o último quadro ficariam iguais. Então céu, colinas e chão têm uma
  régua: a marca *k* fica em x = 128·*k* (unidades da camada), com 8 de largura e 8·(*k* + 1) de
  comprimento, pendurada do topo no céu, subindo do horizonte (y = 280) nas colinas e da borda de
  baixo no chão; o comprimento diz qual marca está onde. A folhagem tem três arbustos em posições
  únicas. **Cores:** cada cor opaca é de um arquivo só e nenhuma é do quadriculado (145,0,190 /
  10,7,17), da lista de `testGameFrameHasNoDebugDrawing` ou do player (`player_*.png`, preto,
  branco e azuis); o script se recusa a gerar se alguma regra falhar. **Placeholders:** removidos os
  15 `cenario/test_<LxA>_<camada>.png` feitos à mão (244 KB, citados só aqui; os
  `test_4673x1620_*` passavam do limite de 4096 da seção 8), que iam junto na build `store` pelo
  `copy_directory_if_different`. Todo `stage_*.png` tem no máximo 640 px de lado.
  **Cópia dos assets na build (achado desta tarefa):** a cópia era um `POST_BUILD` do
  `pointclick`, então só rodava quando o binário era religado, e o `copy_directory_if_different`
  nunca apaga: a `store` compilou sem os `stage_*.png` e com os `test_*.png`. Virou o alvo
  `pointclick_assets` (`cmake/MirrorAssets.cmake`), do qual o `pointclick` depende: a cada
  build copia o novo e o mudado e apaga o que saiu da fonte. Como o CLion roda o jogo sem
  `--rooms` e o `save` do editor grava na cópia, o script só substitui ou apaga arquivos que ele
  mesmo copiou (SHA-1 num manifesto em `build/<preset>/pointclick_assets_<config>.sha1`); o que
  mudou na cópia fica e gera `aviso:`. Numa pasta de build anterior (sem manifesto), cópia mais
  velha que a fonte é trocada e o que só a cópia tem é listado uma vez. `pointclick_assets_mirror`
  (`cmake/MirrorAssetsTest.cmake`) cobre primeira cópia, fonte mudando, arquivo editado ou só da
  cópia, pasta sem manifesto e as travas (mesma pasta; cópia dentro da fonte ou em volta dela);
  cinco mutações do script (sempre sobrescrever, nunca apagar, não limpar pasta vazia, sem trava,
  sem a regra da pasta antiga) o fazem falhar. Conferido na `store`: PNG novo entra e PNG apagado
  sai sem religar o binário (mesmo mtime), e a pasta fica igual a `assets/`. Ocultos (nome
  começando com `.`) não são copiados: o `.DS_Store` que o Finder grava em `assets/` ia para o
  pacote `store`. Os que a primeira versão já tinha copiado saíram (3 por pasta de build), e um
  oculto feito na própria cópia fica, sem aviso; mais três mutações conferidas no teste.
- [x] **M2-30 · M · Arg. não — Sala `stage` e suas regras.**
  `assets/rooms/stage.room` (2560×720, `[spawn west]`/`[spawn east]`, camadas `sky`, `hills`,
  `ground`, `foliage`; objeto `pillar` com `baseline`; hotspots `window` e `invisible_wall` sólido)
  e `stage.rules` (`window` → `say`, `pillar` → `say`, `[use_item * invisible_wall]` curinga se
  couber). **Pronto quando:** `pointclick --rooms assets/rooms --room stage west` abre e a câmera
  rola; `--check` sem `aviso:`. Junto, o caso que a M2-28 deixou: o par `pointclick_exec_*` com
  `--room stage west --exec layers --exec state` (saída 0 e o texto das quatro camadas em ordem).
  **Números da arte (M2-29), para a sala usar os mesmos.** Camadas na ordem do arquivo, todas em
  `position = 0, 0` (o PNG é 4 vezes menor que o `size`):

  | Camada | `plane` | `image.file` (PNG) | `size` | `scroll_factor` |
  | --- | --- | --- | --- | --- |
  | `sky` | `back` | `cenario/stage_sky.png` (400×180) | `1600, 720` | `0.2, 0` |
  | `hills` | `back` | `cenario/stage_hills.png` (480×180) | `1920, 720` | `0.5, 0` |
  | `ground` | `back` | `cenario/stage_ground.png` (640×180) | omitido (a sala) | omitido (`1, 1`) |
  | `foliage` | `front` | `cenario/stage_foliage.png` (640×180) | omitido (a sala) | `1.3, 1` |

  Cobertura sem aviso: o céu passa do mínimo (1600 ≥ 1280 + 1280 × 0,2 = 1536) e as colinas têm
  o mínimo exato (1920). O chão pintado começa em y = 280 e é transparente acima, menos a parede de
  tijolos (x 360 a 600, y 40 a 280); `room.walkable_y` fica em 280 ou abaixo (a `wide` usa 300).
  Pintado no `ground` (fator 1, a única camada com que um hotspot alinha): a janela em
  `400,60,160,120` (hotspot `window`) e a cerca em `1500,300,64,200` (hotspot `invisible_wall`,
  `type = solid`, `collision = 0,0,64,200`). Objeto `pillar`: `bounds = 900,240,96,300`,
  `baseline = 296`, `sprite.file = cenario/stage_pillar.png` (24×75; a base termina na baseline e
  os 4 de baixo são transparentes). Arbustos da folhagem em x 224 a 416, 992 a 1184 e 1760 a 1952
  (unidades da camada; na tela, x − 1,3 × câmera), de y 544 a 720. Mudou um número? Mude o script
  e a sala juntos.
  Feito em 08/12/2026, sem mudar nenhum número da tabela (nem o script, nem
  `assets/sprites/README.md`). Parâmetros de sala, perspectiva e player copiados da `wide`, com
  `room.wall_y = 280` (o horizonte pintado) e `room.walkable_y = 300` (os pés ficam 20 abaixo do
  começo do chão, como na `wide`); sem `wall.*`/`floor.*`, que só o fundo procedural usa.
  **Decisões:** (1) **Pilar sólido só na base**: `type = solid`, `collision = 0,276,96,20` (y 516
  a 536 da sala; com o `collision.padding` de 40 × 8, o chão fecha de x 860 a 1036 e de y 508 a
  544). O player contorna a base e passa atrás do fuste: andando de `west` até x 1300 em y 450 a
  rota cruza x 860 a 1036 sempre em y 450 (pés acima de 536, atrás), e um clique em 948, 580 para
  na frente (abaixo). Decoração deixaria o player atravessar a base e ficar "dentro" do pilar; sólido
  inteiro (y 240 a 536) não deixaria ficar atrás. Clicar no pilar leva sempre à frente dele
  (944, 592: o ponto de chegada de objeto sólido é o centro da base, e o mais perto fora da colisão
  é embaixo), e todo clique dentro de `bounds` escolhe o pilar; para a M2-31 ficar atrás, o player
  tem de ser parado no meio da travessia (ou o teste confere a profundidade durante ela).
  (2) **Spawns** `west` em 160, 450 olhando para a direita e `east` em 2400, 450 olhando para a
  esquerda, como na `wide`: dentro do chão, longe das colisões (pilar x 860 a 1036, cerca x 1460 a
  1604) e fora dos arbustos (y ≥ 544). (3) **Janela acima do chão**: o hotspot é decoração sem
  `baseline`, então o ponto de chegada é o pé dele (480, 180), preso ao chão: o player anda até
  480, 300 e o `say` sai (conferido num caso temporário com o `WalkthroughDriver`, retirado depois).
  A cerca desvia a rota por baixo (y 528, fora do 300 a 508 que ela fecha). `stage.rules`:
  `[interact window]`, `[interact pillar]` e `[use_item * invisible_wall]` (a curinga de item no
  objeto responde com qualquer item; conferido com `brass_key`).
  **Testes:** `pointclick_exec_stage_layers` (sai com 0) e `pointclick_exec_stage_layers_report`
  (`camadas: 4`, as quatro linhas em ordem com plano e fator, depois `> state`). No regex do CMake
  o ponto literal é `\\.`: o `\.` da M2-28 chegava ao CTest como `.` e casava com qualquer
  caractere (no `CTestTestfile.cmake` gerado agora aparece `0\.5`). Mutações conferidas num
  projeto CTest à parte com os dois regex: `sky`/`hills` trocadas na sala, `0x2` no lugar de `0.2`
  e `1x3` no lugar de `1.3` não casam; o regex antigo da M2-28 aceitava `0x5` e o corrigido não.
  Golden `tests/fixtures/object_fields/stage.room` gerado e lido (pilar com `baseline = 296`, a
  base de colisão e o sprite como clip `idle`; os dois hotspots); nenhum outro golden mudou.
  `testRoomsWithoutLayersSaveUnchanged` não precisou de caso novo: ele pula a `stage`, e o golden
  acima já cobre a sala real (texto gravado igual e `requireSameRoom`, que compara as camadas).
  `--check`: 8 salas, 0 aviso. Quadros `--screenshot` de `west` e `east` conferidos pela régua:
  em `west` a marca *k* do céu e do chão está em x = 128·*k*; em `east` (câmera 1280) a marca em
  x = 0 é a 2 no céu (deslocado 256) e a 10 no chão (1280); janela, pilar, cerca (x 220 na tela
  em `east`) e arbustos onde a tabela diz. `ctest` 27/27 na `debug` e 16/16 na `store`.
- [x] **M2-31 · M · Arg. sim — Percurso jogado da `stage`.**
  `testWalkthroughStage` em `tests/WalkthroughTests.cpp` com o `WalkthroughDriver`: clicar no
  hotspot (`clickObject`), conferir o `say`; andar de um lado ao outro com a parede invisível no
  caminho (a rota desvia, `isObjectSolid`); ficar acima e abaixo da baseline do pilar e conferir
  `depth()` contra `player().feet().y`; `saveAndResume` mantém tudo. **Pronto quando:** passa sozinho
  (`--test-case=`) e em ordem aleatória.
  Feito em 08/12/2026 direto (um arquivo só, sem briefing), sem mudar a sala, o driver nem o save
  (versão 3). `testWalkthroughStage`: entra por `west` (pés 160, 450, câmera 0);
  `clickObject("window")` escolhe o hotspot acima do chão e o player para em 480, 300 com a fala. Pilar:
  `depth()` = 536; andando para 1300, 450, um `waitUntil` para o player com os pés em x 948 (dentro
  do fuste, x 916 a 980) ainda em y 450, atrás; depois parado em 1010, 450 (atrás, fora de `bounds`,
  para o clique não escolher o pilar) e em 948, 580 (na frente), e o clique no pilar fala e deixa
  os pés abaixo de 536. Cerca: `expectObjectSolid`, `canStandAt` falso em 1532, 450 e 1532, 310 e
  verdadeiro em 1532, 560; na ida de 1300 a 1800 em y 450 os pés passam por x 1500 a 1564 abaixo de
  y 500 (a rota desvia) e chegam a 1800, 450; `[use_item * invisible_wall]` responde à
  `brass_key`. `saveAndResume` em 1700, 450 devolve sala, pés, direção, item, a cerca sólida e o
  chão fechado nela, e a profundidade do pilar. A entrada `east` começa com a câmera em 1280.
  As consultas passam sempre por `play.game()`, porque o `saveAndResume` troca o `Game`.
  Passa sozinho e com `--order-by=rand` (sementes 1, 7, 42, 1234, 99999). Mutações na sala, cada
  uma falhando o teste: cerca sem `type = solid`, pilar sólido inteiro (`collision = 0,0,96,296`),
  pilar sem `baseline`, pilar como decoração, `window` sem regra e a curinga trocada de objeto.
- [x] **M2-32 · M · Arg. sim — Pixels da `stage` em frame headless.**
  Em `tests/SpriteTests.cpp`: frame da sala real com a câmera no início e no fim da sala; o céu
  (fator 0,2) anda menos que o chão (fator 1); a folhagem (fator 1,3) cobre o player na posição
  marcada; o pilar cobre o player só acima da baseline. Mutação conferida: trocar `plane` ou
  `scroll_factor` de uma camada falha o teste. Use a régua da M2-29 (marca *k* em x = 128·*k*,
  8·(*k* + 1) de comprimento) e as cores das constantes de `scripts/make_playground_art.py`; amostre
  no meio de uma marca (largura 8), longe das bordas que o vizinho mais próximo pode mover em 1 px.
  Feito em 25/12/2026 direto (um arquivo só), sem mudar a sala, a arte nem a engine; nenhum bug
  encontrado. `testStagePixels` carrega `stage.room` pela `RoomLibrary` (PNGs e player reais) e
  confere que o player ficou onde foi pedido (posição bloqueada seria trocada pela livre mais
  próxima). Fatores, posições e cores estão escritos no teste, não lidos da sala.
  **Paralaxe:** nos dois spawns (câmera 0 e 1280), cada marca é conferida pela coluna (meio, e 4 px
  para fora dos dois lados) e pelo comprimento (4 px antes e depois da ponta). Câmera 0: céu 2 e 7,
  colinas 1 e 6, chão 1 e 6; câmera 1280: céu 7 e 11, colinas 6 e 11, chão 13 e 18. A marca 7 do
  céu vai de 896 a 640 e a 6 das colinas de 768 a 128. A folhagem (1,3) é conferida pela borda
  esquerda do pé escuro dos arbustos (y 704).
  **Folhagem:** pés em 320, 640 (câmera 0) e 1000, 640 (câmera 360); no pixel da manga do player
  (330, 600 e 650, 600 na tela) sai a cor da folha, e o mesmo frame sem a camada mostra o player.
  **Pilar:** a base com padding (y 508 a 544) fecha as células de 32 inteiras, então os pés só param
  acima de y 480 ou a partir de 576. Nessas posições não existe pixel opaco do player comum aos dois
  casos (atrás ele acaba em y 476, na frente começa em 482, medido em todos os clips). Por isso são
  dois pixels, cada um com o seu controle: 954, 438 com os pés em 470 (pedra; player quando a
  sala não tem o pilar) e 954, 509 com os pés em 580 (player; pedra com os pés em 470). O **mesmo**
  pixel (954, 497) é comparado com os pés em 534 e 538 numa cópia da sala em memória em que só a
  colisão do pilar sai (`type = decoration`): não é um frame jogável, mas arte, `bounds` e
  `baseline` são os da sala.
  **Mutações** em `stage.room`, desfeitas, cada uma falhando o teste: folhagem em `back`; céu 0,3 e
  0,25; colinas 0,6 e 0,45; chão 0,9 e 0,95; folhagem 1; pilar sem `baseline`, com 200 e com 290.
  Com céu 0,3, colinas 0,6 e chão 0,9 a coluna continua certa e só o comprimento acusa.
  **Limitação:** sem `baseline` a profundidade só vai de 536 a 540, faixa em que ninguém pode parar;
  quem acusa essa mutação (e a de 290) é a cópia sem colisão. Nos frames jogáveis só uma `baseline`
  bem menor aparece (200: o player com os pés em 470 passa para a frente).
  Passa sozinho e com `--order-by=rand` (sementes 1, 42 e 1234); `ctest` 27/27 na `debug`.
- [x] **M2-33 · S · Arg. sim — Janela real (manual).**
  Abrir `pointclick --rooms assets/rooms --room stage west` numa janela Metal e conferir: nenhuma
  costura nas bordas das camadas ao rolar, paralaxe suave com o VSync, `show hotspots 1` mostra os
  contornos, o quadriculado roxo aparece ao renomear um PNG. Registrar em `docs/ROADMAP.md`, seção
  3.3 (execução em janela real, como as verificações do F2).
  Feito em 25/12/2026 num MacBook com M5 (macOS 27.3.1, tela interna a 60 Hz, `renderer=metal`,
  VSync ligado); o detalhe, com quem viu o quê, está em `docs/ROADMAP.md`, seção 3.3. Nenhuma costura
  nem tremor: o deslocamento das camadas **não** foi arredondado ao pixel. O contorno da cerca sai
  amarelo e não ciano, porque a base de colisão dela tem o mesmo retângulo do hotspot e é
  desenhada por cima (ordem proposital do `DebugOverlay`); em ciano fica só o ID.
  **Ajuste da paralaxe no editor (pedido durante a conferência):** o painel ganhou duas linhas por
  camada, `layer.<id>.scroll_x` e `layer.<id>.scroll_y` (0 a 4, passo 0,05), que as setas e o
  `set` mudam como os parâmetros da sala, com `undo`, `reset`, `save` e `--exec`. Elas só existem
  em `debug/EditorParameters`: não entram em `RoomParameters`, que é também o que o `.room` lê e
  grava, e o arquivo continua só com `scroll_factor`. O status avisa quando o fator faz uma camada
  `back` acabar antes do fim da sala (o `--check` só avisa quando nenhuma `back` cobre a tela), e o
  painel mostra a página. O passo das setas passou a arredondar em milésimos, também nos outros
  parâmetros (evita gravar `0.35000002`). `testLayerParallaxParameters` em `tests/EditorTests.cpp`;
  setas, `set`, aviso e `reset` conferidos na janela.

### F7 — Documentação e fechamento

- [x] **M2-34 · M · Arg. sim — `GAME_DESIGN.md` definitivo.**
  A seção da M2-01 vira o guia final: chaves, validações, receita "pintar uma sala em três
  passos", dicas (tamanho mínimo da camada, hotspot sobre paralaxe só alinha com o fator 1), linha do
  `stage` na tabela de playgrounds, comandos novos na tabela do editor.
  Feito em 25/12/2026, só documentação. Cada chave, limite e mensagem foi conferido no código e com
  salas quebradas numa pasta temporária. **Divergências corrigidas:** o exemplo punha `ground` antes
  de `sky`, e o céu opaco cobria o chão (visto num `--screenshot`; o `--check` não acusa; o esboço
  da seção 4 tem a mesma ordem e ficou como histórico); `image.frames`/`fps`/`loop` são aceitas e
  gravadas, mas a camada mostra sempre o primeiro quadro (quadros 1, 20 e 45 idênticos); o corte e o
  `image.flip_x` já funcionam; o ponto de chegada de objeto sólido é o meio da borda de baixo da base,
  não o centro; `collision` num hotspot `decoration` vale depois de `set_solid`; duas frases antigas
  ainda davam a profundidade como `bounds.y + bounds.h`. **Limites do aviso de cobertura,
  documentados:** fundo fatiado o dispara sem haver buraco, e transparência na camada mais ao fundo
  não o dispara. A receita foi seguida passo a passo numa sala sem camadas; exemplo e receita
  passam no `--check` sem `aviso:`. M2-14 e M2-15 continuam por fazer e não aparecem como prontas.
- [x] **M2-35 · S · Arg. sim — `ARCHITECTURE.md`, `AGENTS.md`, `README.md`.**
  Módulos novos (`game/RoomLayer`, `graphics/LayerRenderer`, `content/ObjectFields` se feito),
  ordem de desenho, e as linhas do mapa do `AGENTS.md`: "Camadas e composição", "Aparência da
  sala", um item novo "Camada, hotspot ou `baseline`" apontando para `Room.hpp`, `RoomFiles.cpp`,
  `LayerRenderer.cpp`, `tests/EditorTests.cpp`. Checar que o contrato "diagnóstico só em `debug/`"
  segue valendo.
  Feito em 25/12/2026. `ARCHITECTURE.md` ganhou a seção "Camadas, hotspots e `baseline`" (ordem do
  quadro, hotspot como `SceneObject`, quem usa `depth()`, save sem mudança) e a linha de
  `content/ObjectFields`; `AGENTS.md`, a linha "Camada, hotspot ou `baseline`", com "Aparência da
  sala" encurtada; `README.md`, a cobertura do fundo entre os avisos e os testes do `ctest` que
  faltavam na lista. **Contrato conferido:** rota, contornos, IDs e painel técnico só são desenhados
  em `src/debug/`; em `graphics/`, `SDL_RenderDebugText` é só a fonte de reserva do
  `TextRenderer`; a build `store` não tem símbolo nem texto dessas visões. `ctest` 27/27 na `debug`.
- [x] **M2-36 · S · Arg. sim — Sementes do fuzz.**
  `tests/fuzz/ParserFuzz.cpp` ganha sementes com `[layer]`, `[hotspot]`, `baseline`,
  `scroll_factor` com vírgula e valores absurdos. Rodar
  `./build/asan/pointclick_parser_fuzz 20000` sem crash nem relatório.
  Feito em 25/12/2026. Três sementes novas, todas aceitas: `stage.room`, `stage.rules` (validada
  contra a sala `stage`) e `first.room+layers`, com o que a `stage` não usa (corte `image.frame_*`,
  `image.pixelated`, `image.flip_x`, `position` negativa, `size` numa camada `front`, `baseline` em
  hotspot decorativo e em sólido com `collision`). O dicionário foi de 28 para 47 entradas:
  cabeçalhos e chaves do M2 como linhas inteiras, eixo faltando ou zero, e os limites 4 e 32768 com
  o valor logo acima; esses números também entram na troca de dígitos. **Resultado:** 20000
  iterações por semente, com as sementes aleatórias 20261111 (padrão) e 7: 240.012 entradas em cada
  (54.315 e 54.329 aceitas), "no crash", nenhum relatório do ASan/UBSan, nenhum "seed refused".
  Nenhum defeito achado: `src/` não mudou e não há teste de regressão novo. `ctest` 27/27 na
  `debug` e na `asan`. Só no macOS (AppleClang), e o fuzz cobre parser, validação e gravação, não o
  desenho nem o `ArtCheck`.
- [x] **M2-37 · M · Arg. não — Verificação completa.**
  `debug`, `asan` e `store` verdes (a loja não deve ter nenhum símbolo de `show hotspots`:
  conferir com `nm`), `format-check`, `pointclick --rooms assets/rooms --check` sem `aviso:`, fuzz,
  sem avisos do compilador. Anotar contagem de testes e data no `docs/ROADMAP.md`.
  Feito em 25/12/2026 sobre `5c2d178`, sem mudar código. Os três presets compilados do zero
  (`--clean-first`) sem nenhum `warning:`: `debug` 27/27, `asan` 27/27 sem relatório, `store` 16/16;
  121 `TEST_CASE` (80 na loja). **Loja:** `nm -C` sem `DebugEditor`, `DebugOverlay`,
  `DiagnosticsOverlay` nem `CommandConsole`, `strings` sem "route, diagnostics, hint, hotspots"; a
  mesma busca acha 57 símbolos e o texto no `debug`. `CommandCatalog` não serve de prova: é nome
  de arquivo, não de símbolo, e dá 0 também no `debug`; no lugar dele, `commandCatalog`,
  `findCommand` e `kViewSwitches` dão 4 no `debug` e 0 na loja. **`--check`:** 8 salas, 0 erros, 0
  avisos. **Fuzz:** 240.012 entradas (20000 por semente), sem crash nem relatório. `format-check`
  limpo.
  **Seção 9, item por item:** (1) `stage` de ponta a ponta: `testWalkthroughStage`,
  `testStagePixels`; (2) os números acima; (3) salas antigas: `testRoomsWithoutLayersSaveUnchanged`
  (arquivo) e, para pixels, `testBackdropPixelsWithoutLayers` mais uma sonda fora do projeto que
  gerou 364 quadros das sete salas (todas as entradas, com cliques e caminhada) com o código de
  `fb0ca8b~1` e com o atual: idênticos (hash de todos os pixels), e um tom de cor trocado em `first` já aparece
  em 52 deles; (4) arte ausente: `testRoomWithMissingArtStillRuns` e `pointclick_check_missing_art`
  (sai com 0); (5) M2-38. Só no macOS, com o renderer de software; a janela real é a da M2-33.
- [x] **M2-38 · S · Arg. não — Fechar o M2 no `ROADMAP.md`.**
  Mover o M2 para a seção 3.1 (com a tabela de "como ficou" e os testes), atualizar o grafo da
  seção 7, o passo 4 da 4.4 e as dependências do M3/M4. Abrir, se valer, um item novo para o que
  ficou de fora (`show_layer` com save v4, hotspot poligonal) e para as opcionais não feitas
  (M2-14, M2-15).
  Feito em 25/12/2026: M2 na seção 3.1, sobras na 5 (`show_layer`, hotspot poligonal, camada animada,
  `repeat_x` e o aviso de PNG acima de 4096 px, que a seção 8 previa e não foi feito), tabela 2.1,
  2.2, 2.3, contagens da 3.2, passo 4 da 4.4, grafo da 7 e a `stage` na 8. Próximo: M3.

---

## 8. Riscos e armadilhas

| Risco | O que fazer |
| --- | --- |
| **Textura grande demais**: uma sala de 8192 px de largura pode estourar o limite de textura da GPU em celular (muitos aceitam 4096). | Aviso no `ArtCheck` para PNG de camada acima de 4096 px de lado (junto da M2-10; **não foi feito**, item aberto no `ROADMAP.md`, seção 5); tiles ficam para o L4. Os playgrounds ficam abaixo disso (a arte do `stage` tem no máximo 640 px de lado, M2-29). |
| **Engasgo no primeiro desenho** de um PNG grande (a carga é síncrona em `SpriteLibrary::imageFor`). | Já é o M9; não mexer aqui. Medido na M2-33: 1,3 a 2,1 ms para os seis PNGs do primeiro quadro da `stage` (pequenos; não vale para arte de tamanho real). |
| **Costura entre camadas** por coordenada fracionária com a câmera interpolada. | `SDL_RenderTexture` com `float`; conferido na janela real (M2-33): não apareceu costura nem tremor, nada foi arredondado. |
| **Salas antigas mudando em silêncio** (placeholder, profundidade, ponto de chegada). | M2-02 trava o comportamento antes; M2-07 prova que o arquivo regravado é igual. |
| **Hotspot sobre camada com paralaxe** não acompanha a imagem (picking é em coordenadas do mundo, fator 1). | Documentar na M2-34; regra de ouro: hotspot casa com a camada de fator 1. |
| **Aggregate init** de `SceneObject` em testes e no loader (`{{}, cor, tipo, {}, id, {}, "idle"}`). | Campos novos entram **no fim** da struct com valor padrão; compilar todos os alvos depois de cada mudança de struct. |
| **Editor descarta comentários do `.room`** ao salvar (M16). | Sem tratar aqui; avisar no `GAME_DESIGN.md` que o `save` do editor reescreve o arquivo. |
| **Ordem de camadas no arquivo** vira significado (quem vem depois desenha por cima). | Documentar; `save` preserva a ordem do arquivo. |

## 9. Definição de pronto do M2

- Uma sala só com PNGs (fundo, paralaxe, primeiro plano, objetos com `baseline`, hotspots) joga de
  ponta a ponta no `stage`, com percurso e frame testados.
- `debug` 100 %, `asan` sem relatório, `store` sem símbolo de diagnóstico, `format-check` limpo,
  `--check` sem `aviso:`, fuzz sem crash.
- Nenhuma sala antiga mudou de arquivo regravado nem de pixel (M2-02/M2-07).
- Arte ausente continua sendo aviso e quadriculado roxo, nunca erro nem parada.
- `docs/ROADMAP.md` registra o que foi feito e o que ficou de fora; este arquivo fica como histórico
  com todas as caixas marcadas, menos as opcionais M2-14 e M2-15.
