# M3 — Verbos, hover e cursor: plano

**Data:** 25/12/2026 · **Origem:** [`ROADMAP.md`](ROADMAP.md), seção 5 · **Estado:** em andamento, 2 de 8 ·
**Tamanho:** 8 tarefas (S ≤ 1 h, M ≤ meio dia, L ≤ 1 dia). Refatiado em 25/12/2026, depois da M3-02.

**Objetivo:** apontar para um objeto mostra o nome dele, o botão direito (ou o toque longo) olha sem
andar, e o autor da sala diz onde o player para e para que lado vira. Tudo por `.room` e `.rules`.

**Fora, com dono:**

| Fora do M3 | Onde entra |
| --- | --- |
| `talk` e `pick_up` | quando houver um jeito próprio de dispará-los; hoje seriam sinônimos de `interact` |
| Ação secundária sobre uma UI | M4: o inventário é a primeira UI aberta fora de cutscene |
| Item no cursor | M4 |
| Cursor com arte própria | M10 |
| Bindings e *snap* do gamepad entre objetos | M11 |
| Nomes traduzidos | M13 |
| Comando do editor para `name`, `approach` e `facing` | M16; até lá, editar o arquivo e usar `load` |

**Save:** continua na versão 3. Nada aqui é progresso.

## Regra das tarefas

Até a M3-02 o plano era fatiado por camada, e cada entrega deixava uma ponta para a seguinte: o `look`
ficou sem botão e sem sala. Daqui em diante cada tarefa é uma fatia inteira. Só está pronta quando:

1. **Dá para usar no jogo.** Nenhuma função, chave ou opção fica sem quem a use.
2. **Está numa sala de `assets/rooms`** e é jogada num `testWalkthrough*`.
3. **Leva junto o que é dela:** documentos, semente no fuzz se mudou formato, `debug`, `asan`, `store`,
   `--check` sem `aviso:` e `format-check`. O que aparece na tela é conferido numa janela real.
4. **O que não der para provar** vai para o `ROADMAP.md` (3.3) na mesma tarefa, dizendo o que falta
   (um aparelho, outro sistema). Não vira promessa para outra tarefa.
5. **Os documentos descrevem só o que existe**, sem citar tarefa futura.

Se aparecer algo que a tarefa precisa e não está escrito, entra nela ou vai para a tabela "Fora".

## Decisões

**T1. No toque, a ação sai ao soltar o dedo.** Hoje ela sai ao encostar
(`SDL_EVENT_FINGER_DOWN` vira `primaryPressed`), então o player já estaria andando quando o gesto
virasse "olhar". Passa a ser:

| Gesto | Resultado |
| --- | --- |
| Soltar antes de 0,5 s, sem sair do lugar | ação primária, no ponto em que encostou |
| Segurar 0,5 s sem sair do lugar | ação secundária **na hora**; soltar depois não faz nada |
| Arrastar mais de 24 px da viewport | não é toque nem toque longo: soltar não age |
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
`use_item`. Para `[look *]` não deixar a sala inteira clicável e muda, o `--check` avisa quando ele
aparece sem `[interact *]`.

**T5. O ponto do ponteiro é guardado na viewport**, e o objeto apontado é recalculado por tick, depois
da câmera. Hoje `Scene::onPointerMove` guarda o ponto do mundo, que envelhece quando a câmera rola.

**T6. No toque só há rótulo com o dedo na tela.** Ele segue o dedo, inclusive ao arrastar, e some ao
soltar. Sem dedo na tela não existe "apontar".

**T7. Chegar a um objeto é uma regra só.** Clique, `use_item` e o efeito `walk_to` param no mesmo
`approach` e viram para o mesmo `facing`. `look` ignora os dois, porque não anda.

## Tarefas

- [x] **M3-01 (M) `TriggerCatalog`, sem mudar comportamento.** Palavra-chave, assinatura tipada e "anda
  até o objeto?" numa tabela, no modelo do `ActionCatalog`; `interact` e `use_item` migram.
  Toca `game/Interaction`, `game/TriggerCatalog` (novo), `content/InteractionFiles`, `Scene` e `Game`.
  *Pronto quando:* parser, gravação e níveis de curinga saem da tabela, com os mesmos textos de erro.
  *Prova:* a suíte atual sem editar nenhum caso, mais o round-trip de toda entrada do catálogo.
  **Feito em 25/12/2026** sobre `cfad2ed`: nenhum caso atual editado; `testTriggerCatalogRoundTrip`
  novo; uma sonda fora do projeto deu a mesma saída no código antigo e no novo (18.624 linhas: erros,
  regravação, níveis e regra escolhida). `walksToObject = false` ainda não tinha gatilho que o usasse: o
  caminho em `Game::startObjectInteraction` foi provado na M3-02.
- [x] **M3-02 (S) `[look <objeto>]` e `[look *]`.** Uma entrada no catálogo + `Game::onSecondary`; comando
  `look <objeto>` no editor e no `--exec`. *Prova:* `testLookTrigger` (não anda, para quem andava,
  curinga, sem regra) e um caso de `--exec`.
  **Feito em 25/12/2026:** `testLookTrigger`, `testLookCommand` e `testExecLooksWithoutWalking`; o
  gatilho entrou com uma entrada, sem tocar no parser. Duas versões quebradas de propósito (sem parar
  o player; andando até o objeto) falham no teste.
  O que ficou aberto (nenhum botão o aciona e nenhuma sala o usa) fecha na M3-03.
- [ ] **M3-03 (M) Olhar com o mouse e o gamepad.** Termina o que a M3-02 abriu.
  - Botão direito e botão norte (livre hoje) viram `TranslatedInput::secondaryPressed`; o `InputRouter`
    barra no painel do editor e entrega a `Game::onSecondary`. Menu de diálogo e cutscene já a ignoram.
  - Regras `look` em `first` e `items`, incluindo `[look *]`; passo `look` no `WalkthroughDriver`.
    `testExecLooksWithoutWalking` passa a usar a sala real, sem a cópia com regras acrescentadas.
  - Aviso do T4 no `--check`, com fixture.
  - *Prova:* roteamento dos dois dispositivos em `EditorTests.cpp`, percurso das duas salas, botão
    direito numa janela real.
- [ ] **M3-04 (M) Toque completo (T1).** Toque age ao soltar, toque longo olha, arrastar não age.
  - Classe pura em `input/`, com tempo injetado; o toque longo dispara no passo de
    `InputRouter::update`. Muda de propósito os casos de `FINGER_DOWN` em `EditorTests.cpp`.
  - Já nasce útil: o `look` das salas da M3-03 passa a responder ao toque longo.
  - *Prova:* `testTouchGesture`, uma asserção por linha da tabela; pular fala e escolher no menu pelo
    toque; player parado enquanto o dedo está na tela. Tempos e sensação num aparelho vão para a 3.3.
- [ ] **M3-05 (L) Nome ao apontar (T2, T5, T6).** Uma tarefa só: a chave, o alvo e o desenho não servem
  para nada separados.
  - `name` em `ObjectFields` (vale para hotspot): uma linha, até 60 caracteres, erro com linha.
  - `Scene::hoveredObject()`: nulo em cutscene, com menu aberto, sobre UI ou painel do editor (hoje o
    `InputRouter` só barra o clique do painel) e sem dedo na tela. O índice "tem regra" é montado ao
    aplicar a sala. O ponteiro do painel técnico (`DiagnosticsOverlay`) segue o T5 junto.
  - `ui/HoverLabel` + `UiPainter` em `UiLayer::hud`: dentro da tela e acima do dedo no toque.
  - Aviso do T2 no `--check`, e por isso nomes em todas as salas; goldens e semente no fuzz.
  - *Prova:* `testHoveredObject` (câmera rolando sob ponteiro parado, objeto escondido, objeto sem nome
    na frente), layout, pixels, percurso, janela real.
- [ ] **M3-06 (S) Cursor de clicável.** Mãozinha do sistema (`SDL_SYSTEM_CURSOR_POINTER`) e outra cor no
  cursor do gamepad sobre objeto com `name`; volta ao normal nos mesmos casos em que o rótulo some.
  *Prova:* pixels do cursor do gamepad; o do sistema, numa janela real.
- [ ] **M3-07 (M) `approach = x, y` e `facing` (T7).** Onde o player para e para que lado vira.
  - Entradas em `ObjectFields`. `approach` substitui o pé do objeto em `interactionApproachPoint` **e**
    em `isWithinInteractionReach`; se não der para pisar ali, vale o alcançável mais próximo, como hoje.
    `facing` vira o player antes da primeira ação. Sem as chaves, nada muda.
  - Usados na porta de `first` e na janela da `stage`; goldens e semente no fuzz.
  - *Prova:* `testApproachAndFacing` (clique, `use_item`, `walk_to`, ponto bloqueado), erro com linha
    para ponto fora da sala, percurso das duas salas.
- [ ] **M3-08 (S) Fechamento.** Não recebe sobra de nenhuma tarefa.
  - Presets do zero e fuzz longo; com os arquivos de sala de antes do M3, os quadros do código
    antigo e do novo são iguais.
  - Decidir se o hotspot poligonal vale a pena, agora com o rótulo mostrando onde o retângulo incomoda.
  - `ROADMAP.md`: M3 na 3.1, próximo passo M4. Este arquivo vira histórico.

**Ordem.** 03 → 04 → 05 → 06 → 08. A 07 não depende de nenhuma e pode entrar em qualquer ponto antes
da 08. Dá para parar depois de qualquer tarefa sem nada pela metade.

## Riscos

- **Toque sem aparelho.** Só eventos sintéticos provam a T1 até existir um build de celular.
- **A M3-05 é a maior.** Dividi-la recria as pontas que esta revisão tirou. Se passar de um dia, a parte
  que pode sair inteira é a do rótulo no toque (T6): vira uma tarefa própria, e até lá o toque funciona
  como na M3-04, sem rótulo.
- **`approach` muda o alcance.** É onde C11 (player "ajeitando" os pés) pode voltar; manter os testes
  dele verdes.
