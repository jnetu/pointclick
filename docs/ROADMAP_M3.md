# M3 — Verbos, hover e cursor: plano

**Data:** 25/12/2026 · **Origem:** [`ROADMAP.md`](ROADMAP.md), seção 5 · **Estado:** não começou ·
**Tamanho:** 11 tarefas (S ≤ 1 h, M ≤ meio dia).

**Objetivo:** apontar para um objeto mostra o nome dele, o botão direito (ou o toque longo) olha sem
andar, e o autor da sala diz onde o player para e para que lado vira. Tudo por `.room` e `.rules`.

**Fora:** `talk` e `pick_up` (sem um jeito próprio de dispará-los seriam sinônimos de `interact`;
com o catálogo da M3-01, cada um custa uma entrada), item no cursor (M4), bindings e *snap* do
gamepad entre objetos (M11), cursor com arte própria (M10), hotspot poligonal (reavaliar ao fim do
M3) e nomes traduzidos (M13).

**Save:** continua na versão 3. Nada aqui é progresso.

## Decisões

**T1. No toque, a ação sai ao soltar o dedo.** Hoje ela sai ao encostar
(`SDL_EVENT_FINGER_DOWN` vira `primaryPressed`), então o player já estaria andando quando o gesto
virasse "olhar". Passa a ser:

| Gesto | Resultado |
| --- | --- |
| Soltar antes de 0,5 s, sem sair do lugar | ação primária, no ponto em que encostou |
| Segurar 0,5 s sem sair do lugar | ação secundária **na hora**; soltar depois não faz nada |
| Arrastar mais de 24 px da viewport | só explora: o rótulo segue o dedo e soltar não age |
| `FINGER_CANCELED`, ir para segundo plano ou segundo dedo | gesto cancelado, sem ação |

- Vale também para menus e para pular fala: um só caminho no toque. Mouse e gamepad continuam agindo
  ao apertar.
- O custo é a ação sair alguns centésimos de segundo depois, ao levantar o dedo. Os números (0,5 s e
  24 px) são ponto de partida: só um aparelho diz se estão bons.

**T2. Hover só destaca quem tem `name`.** `[interact *]` torna todo objeto clicável, então destacar
"quem tem regra" acenderia a sala inteira.

- Rótulo e cursor de "clicável" aparecem só em objeto com `name`. Sem `name`, o objeto continua
  respondendo ao clique, mas em silêncio.
- O objeto apontado é **o mesmo que o clique escolhe** (`Scene::pick`). Se um objeto sem nome está na
  frente de um com nome, não aparece rótulo: mostrar o de trás seria mentir sobre o clique.
- Para não esquecer: o `--check` avisa (`aviso:`) de objeto com regra própria `interact` ou `look` e
  sem `name`. Curinga não conta, como no aviso de hotspot sem regra.

**T3. `look` não anda.** Resolve na hora, de onde o player estiver; se ele andava, para e a interação
pendente é cancelada. Sem regra `look` que sirva, a ação secundária não faz nada.

**T4. Um alvo só para os dois botões.** `pick` não depende do verbo, senão o rótulo mudaria conforme o
botão. O clique primário em objeto que só tem `look` anda até ele, como hoje num objeto que só tem
`use_item`.

**T5. O ponto do ponteiro é guardado na viewport**, e o objeto apontado é recalculado por tick, depois
da câmera. Hoje `Scene::onPointerMove` guarda o ponto do mundo, que envelhece quando a câmera rola.

## Tarefas

Em ordem; cada uma deixa o `ctest` verde.

**A. Verbo `look`**

- [ ] **M3-01 (M) `TriggerCatalog`, sem mudar comportamento.** Palavra-chave, assinatura tipada e "anda
  até o objeto?" numa tabela, no modelo do `ActionCatalog`; `interact` e `use_item` migram.
  Toca `game/Interaction`, `game/TriggerCatalog` (novo), `content/InteractionFiles`, `Scene` e `Game`.
  *Pronto quando:* parser, gravação e níveis de curinga saem da tabela, com os mesmos textos de erro.
  *Prova:* a suíte atual sem editar nenhum caso, mais o round-trip de toda entrada do catálogo.
- [ ] **M3-02 (S) `[look <objeto>]` e `[look *]`.** Uma entrada no catálogo + `Game::onSecondary`; comando
  `look <objeto>` no editor e no `--exec`. *Prova:* `testLookTrigger` (não anda, para quem andava,
  curinga, sem regra) e um caso de `--exec`.

**B. Entrada**

- [ ] **M3-03 (S) Ação secundária.** `TranslatedInput::secondaryPressed`: botão direito e botão norte do
  gamepad (livre hoje). O `InputRouter` a entrega na mesma ordem do clique: painel do editor, UI,
  mundo; em cutscene não faz nada. *Prova:* roteamento em `EditorTests.cpp`.
- [ ] **M3-04 (M) Gesto de toque (T1).** Classe pura em `input/`, com tempo injetado; o toque longo dispara
  no passo de `InputRouter::update`, sem depender de evento novo do SDL. Muda de propósito os casos de
  `FINGER_DOWN` em `EditorTests.cpp`. *Prova:* `testTouchGesture`, uma asserção por linha da tabela, e
  o player parado enquanto o dedo está na tela.

**C. Objeto apontado**

- [ ] **M3-05 (S) `name` por objeto.** Entrada em `ObjectFields` (vale para hotspot), aviso do T2 no
  `--check`, nomes nas salas de `assets/rooms`. *Prova:* round-trip, goldens e fixture do aviso.
- [ ] **M3-06 (M) `Scene::hoveredObject()` (T5).** Nulo em cutscene, com menu aberto, sobre UI ou painel do
  editor (hoje o `InputRouter` só barra o clique do painel) e após soltar o dedo. "Tem regra" vira um
  dado por objeto montado ao aplicar a sala, para o custo por tick ser O(objetos). *Prova:*
  `testHoveredObject`, com a câmera rolando sob um ponteiro parado e objeto escondido.
- [ ] **M3-07 (M) Rótulo.** `ui/HoverLabel` (texto e posição com `TextMetrics`, dentro da tela, acima do
  dedo no toque) + `UiPainter` em `UiLayer::hud`. *Prova:* layout em `TextLayoutTests.cpp`, pixels em
  `SpriteTests.cpp`, e `Renderer::render` intocado.
- [ ] **M3-08 (S) Cursor.** Cursor de mãozinha do sistema (`SDL_SYSTEM_CURSOR_POINTER`) e outra cor no
  cursor do gamepad quando há objeto com `name`. *Prova:* pixels do cursor do gamepad; o do sistema só
  se confere numa janela.

**D. Chegada**

- [ ] **M3-09 (M) `approach = x, y` e `facing`.** Entradas em `ObjectFields`. `approach` é um ponto da
  sala e substitui o pé do objeto em `interactionApproachPoint` **e** em `isWithinInteractionReach`;
  se não der para pisar ali, vale o alcançável mais próximo, como hoje. `facing` vira o player ao
  chegar, antes da primeira ação. Sem as chaves, nada muda. *Prova:* `testApproachAndFacing` e erro com
  linha para ponto fora da sala.

**E. Fechamento**

- [ ] **M3-10 (S) Playground e fuzz.** `look`, `name`, `approach` e `facing` em salas que já existem,
  percurso jogado, sementes no fuzz. *Prova:* `testWalkthrough*` e `--check` sem `aviso:`.
- [ ] **M3-11 (S) Verificação e documentos.** `debug`, `asan`, `store`, fuzz, `format-check`; janela real
  para rótulo e cursor; `GAME_DESIGN`, `ARCHITECTURE`, `AGENTS` e `ROADMAP`.

**Dá para parar** depois do bloco A (olhar pelo `--exec`), do B (olhar jogando) ou do C (com rótulo).
A M3-09 não depende dos blocos B e C.

## Riscos

- **Toque sem aparelho.** A T1 só será provada com eventos sintéticos. Fica como verificação em aberto
  no `ROADMAP.md` (3.3) até existir um build de celular.
- **M3-01 mexe no centro do jogo.** Por isso vem sozinha e sem mudança de comportamento: se um teste
  atual precisar ser editado, a migração está errada.
- **`approach` muda o alcance.** É onde C11 (player "ajeitando" os pés) pode voltar; manter os testes
  dele verdes.
