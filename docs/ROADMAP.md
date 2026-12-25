# Revisão geral e roadmap da engine

**Data:** 10/11/2026 · **Commit revisado:** `65bf916` · **Escopo:** todo `src/`, `cmake/`, `assets/`,
`docs/` e a estrutura dos testes. Substitui a revisão de 09/11/2026 (commit `bd26b9e`); os
identificadores dos itens (C, D, F, M, L) foram mantidos, porque o código e os outros documentos
os citam.

**Atualização de 11/11/2026:** C13, D9, D10 e D11 foram concluídos (mudanças feitas sobre
`65bf916`) e passaram para a seção 3.1. O resto do documento continua sendo a revisão de 10/11.

**Segunda atualização de 11/11/2026:** D12 (erros de sala com linha), F8 (aviso de arte ausente)
e C4 (animação de objeto que persiste, save versão 3) foram concluídos sobre `f1af9f1` e passaram
para a seção 3.1. Com eles o `ctest` tem 10 testes (9 na build sem ferramentas): debug 10/10,
ASan + UBSan 10/10 sem relatório, Release com `-DPOINTCLICK_ENABLE_TOOLS=OFF` 9/9, nenhum aviso
do compilador. A tabela da seção 1 continua registrando os números da revisão de 10/11.

**Terceira atualização de 11/11/2026:** a maior parte do M17 foi concluída sobre `344ac15` e
passou para a seção 3.1: testes em doctest (62 casos nomeados), `.github/workflows/ci.yml`
(macOS, Linux clang/gcc, Windows MSVC, ASan + UBSan, build de loja), presets `asan` e `store` e o
fuzz dos parsers como target opcional. **A CI foi escrita e conferida comando a comando no
macOS, mas ainda não rodou no GitHub Actions**: Linux, Windows/MSVC e o próprio workflow seguem
sem prova (seção 3.3). *(Superado em 14/11/2026: a CI foi removida; ver a atualização abaixo.)*

**Atualização de 13/11/2026:** F2 (comandos de sessão no editor) foi concluído junto com o
`CommandCatalog` da seção 2.1 e com o modo headless `--exec`/`--exec-file`, sobre `bb818fb`, e
passou para a seção 3.1. O `ctest` tem 13 testes (9 na build sem ferramentas): debug 13/13,
ASan + UBSan 13/13, loja 9/9, sem avisos do compilador.

**Segunda atualização de 13/11/2026:** F3 (playgrounds por mecânica + teste de percurso) foi
concluído sobre `657307d` e passou para a seção 3.1. Salas novas `wide`, `door`, `lever`, `talk` e
`items`, `first` ↔ `gallery` ligadas por porta e `[spawn]`, arte sintética gerada por script e um
`WalkthroughDriver` que joga os assets reais sem janela. O `ctest` tem 19 testes (12 na build sem
ferramentas): debug 19/19, ASan + UBSan 19/19, loja 12/12, sem avisos do compilador.

**Atualização de 14/11/2026:** a **CI hospedada deixou de ser exigência e foi removida**
(`.github/workflows/ci.yml` apagado). O único run (11/11) nem iniciou: a conta do GitHub estava
bloqueada por billing, e o GitHub Actions é pago e não serve ao fluxo do projeto. A verificação
passa a ser só local: presets `debug`, `asan` e `store`, `ctest` e `pointclick --rooms
assets/rooms --check`. Windows/MSVC e Linux continuam **sem prova** e agora sem previsão de
prova automática; o que ficou em aberto está na seção 3.3. Os presets, o fuzz e
`POINTCLICK_WARNINGS_AS_ERRORS` seguem no projeto.

**Atualização de 25/12/2026:** o **M2 (fundo, camadas e hotspots) foi concluído** e passou para a
seção 3.1; o que ficou de fora está na seção 5. Verificação final sobre `5c2d178`, com os três
presets compilados do zero (Apple clang 21, SDL3 3.4.20, SDL3_ttf 3.2.2), sem nenhum `warning:`:
debug 27/27, ASan + UBSan 27/27 sem relatório, loja 16/16; 121 `TEST_CASE` (80 na loja). O binário
da loja (649 KB) não tem símbolo nem texto das ferramentas, `--check` dá 8 salas, 0 erros e 0
avisos, e o fuzz fez 240.012 entradas sem crash. Os formatos ganharam só chaves opcionais e o save
continua na versão 3. Tudo só no macOS; Windows, Linux e celular seguem sem prova (3.3).

**Segunda atualização de 25/12/2026:** antes de abrir o M3, dois itens foram fechados sobre
`5c2d178` e passaram para a seção 3.1: **F9** (objeto que começa escondido, `visible = 0`) e **D13**
(registro de UIs no `Renderer`). O plano do M3 está em [`ROADMAP_M3.md`](ROADMAP_M3.md), já com as
decisões de toque longo e de *hover*. Cinco achados do fechamento do M2 ganharam lugar nas tarefas em
que são resolvidos: M1 (falas longas), M5 (rota velha e troca de sala triplicada), M6 (`wait`) e M9
(PNG acima de 4096 px). Presets do zero, sem `warning:`: debug 27/27, ASan + UBSan 27/27, loja 16/16;
124 `TEST_CASE` (82 na loja); fuzz com 480.024 entradas sem crash; save na versão 3.

Este projeto é a **engine**; história, personagens e música ficam nos jogos construídos sobre
ela. Aqui só entram mecânicas e *playgrounds* pequenos para testá-las. As listas abaixo seguem
esse recorte.

Convenção dos itens: **o quê** · evidência · onde mexer · esforço estimado. "Toca" lista os
arquivos que mudam, para medir se a feature entra sem espalhar edições.

---

## 1. O que foi verificado nesta revisão

| Verificação | Resultado |
| --- | --- |
| `cmake --preset debug` + build + `ctest` (clang, SDL3 3.4.20 e SDL3_ttf 3.2.2 do sistema) | 8/8 testes passam, nenhum aviso com `-Wall -Wextra -Wpedantic -Wconversion -Wshadow` |
| Build com ASan + UBSan (pasta temporária) | 8/8 passam, nenhum relatório dos sanitizers |
| Build Release com `-DPOINTCLICK_ENABLE_TOOLS=OFF` (loja) | compila sem avisos, 7/7 passam, executável de 583 KB, nenhum símbolo de `DebugEditor`/`DebugOverlay`/`DiagnosticsOverlay` no binário (`nm`) |
| `pointclick --check` nos assets e na pasta quebrada (pelo `ctest`) | passa nos assets; falha de propósito em `tests/fixtures/broken_rooms` |
| Leitura de todo `src/` contra os contratos do `AGENTS.md` | cada item ✅ da revisão anterior foi conferido no código; desvios novos nas seções 2 e 4 |
| Sonda de desempenho em Release, ligada a `pointclick_game` | números da seção 2.3; **zero alocações de heap** em `Game::tick`, andando ou parado |
| Sonda de overflow sob UBSan | confirmou o bug C13 (corrigido em 11/11, seção 3.1) |

**Não verificado nesta revisão:** execução em janela/GPU real, Windows/MSVC, Linux, Android, iOS
e consoles (não há projetos de empacotamento nem CI), medição em hardware fraco, e o fuzz dos
parsers (rodado na revisão de 09/11, não repetido; os parsers mudaram pouco desde então, mas
ganharam `ArgType::integer`, `facing`, curingas e `flip_x`). As alocações do lado do render foram
conferidas só por leitura. A lista de verificações em aberto está na seção 3.3.

---

## 2. A proposta ainda está sendo respeitada?

Resposta curta: **sim nas três frentes para o que existe hoje no desktop**. Modularidade e
desempenho estão garantidos por build e teste; multiplataforma está respeitada no código, mas
continua sem nenhuma prova fora do macOS. O que falta é o que o roadmap já previa, mais os
desvios pequenos listados abaixo.

### 2.1 Modularidade

**Respeitada.** Um target por camada com o linker recusando dependência proibida; o teste
`pointclick_layer_includes` passa; a build de loja não carrega nenhum código de ferramenta;
`pointclick_tests` linka só `content` + `game`. Saída do domínio só por `GameEvent` (nenhum
`consumeX()`); `Game::session()` é só leitura e as mudanças externas passam por
`Game::changeSession`; carga transacional em `Scene::apply`. Os catálogos seguraram a prova das
últimas features: `add_flag`, `flag_at_least`, `flag_equals` e `face` entraram como entradas do
`ActionCatalog` (mais um `ArgType` e, no `face`, um método do `ScriptHost`), sem tocar no parser
nem no serializador.

**Desvios encontrados** (pequenos, viraram itens). Os três já foram corrigidos (seção 3.1): a
base de colisão vermelha que `EntityRenderer::drawObject` pintava também na build de loja (D10),
o `ARCHITECTURE.md` atrás do catálogo e da ordem das regras curinga (D9) e os erros de
`Room::validationError`, que chegavam ao designer sem número de linha, ao contrário de `.rules`
e `.dlg` (D12).

**Onde uma feature nova ainda espalha edições** (o que mais importa para o objetivo de "entrar sem
mexer em tantos arquivos"; ✅ marca o que já foi resolvido):

| Ponto | Hoje exige tocar | Proposta |
| --- | --- | --- |
| Gatilho novo (`look`, `talk`, `on_enter`) | ✅ resolvido na M3-01: um valor em `InteractionTriggerKind` + uma entrada em `kTriggers` ([game/TriggerCatalog.cpp](../src/game/TriggerCatalog.cpp)) + quem o dispara em `Game`. Um argumento que não seja objeto nem item (zona, M5) ainda pede campo novo em `InteractionTrigger` | `TriggerCatalog` no modelo do `ActionCatalog` ✅ |
| Campo novo de objeto (`name`, `approach`; foi o caso do `baseline` e do `visible`) | ✅ leitura e gravação resolvidas no M2: membro em `SceneObject` + uma entrada em `kFields` ([content/ObjectFields.cpp](../src/content/ObjectFields.cpp)), sem tocar em `RoomFiles`. Continuam manuais: a regra de valor em `Room::validationIssue`, o comando do editor (`move`/`size`/`base` são fixos em `objectCommand`; não há comando para `baseline`) e a tabela do `GAME_DESIGN.md` | `ObjectFields` (chave, leitura, escrita, omissão) ✅; um comando genérico do editor que leia a mesma tabela (M16) |
| Campo novo de clip (foi o caso do `flip_x`) | `SpriteClip`, cadeia de `if` em `SpriteFields::parse`, lista manual em `SpriteFields::write`, tabela do `GAME_DESIGN.md` | tabela de campos no modelo do `ObjectFields` |
| Campo novo de camada (`repeat_x`) | `RoomLayer` (e o `operator==`), cadeia de `if` em `parseLayerField` e escrita manual em `writeLayer` ([RoomFiles.cpp](../src/content/RoomFiles.cpp)), `Room::validationIssue`, tabela do `GAME_DESIGN.md` | só vale uma tabela se as camadas ganharem mais chaves (hoje são quatro, mais as de `image.*`) |
| Comando novo do editor | ✅ resolvido no F2: uma entrada + uma função em `kCommands` ([debug/CommandCatalog.cpp](../src/debug/CommandCatalog.cpp)); `DebugEditor::submit` só repassa a linha ao `CommandConsole` | `CommandCatalog` (nome, uso, descrição, função) ✅; `help` e a lista do painel saem dele, e o `--exec` usa o mesmo catálogo |
| UI de gameplay nova (inventário, menu) | ✅ resolvido no D13: módulo em `ui/` + um `UiPainter` em `graphics/` + duas linhas de registro em `Application`; `Renderer::render` não muda | `Renderer::addUi(UiLayer, UiPainter*)` ✅ |
| Campo novo no save | `SessionState`, `SessionSnapshot` (+ `validationError`, `snapshot`, `restore`), `SaveFiles::parse` e `serialize` | tabela de campos do save (chave → ler/gravar) ou, no mínimo, um teste que falha quando um campo do snapshot não é serializado |
| Ator além do player | `Room` carrega `playerAnimations`, `playerBaseSize`, velocidades e `playerStart` | definição `Actor` própria (M7) |
| Jogo que precisa de uma ação própria | editar `ActionCatalog.cpp` da engine (vetor estático) | catálogos registráveis (L1) |

### 2.2 Multiplataforma

**Respeitada no código, não comprovada fora do macOS.** O que está no lugar: leitura por
`SDL_IOStream` em todos os formatos, nas fontes e nos PNGs (`SDL_LoadPNG`); caminhos UTF-8
(`u8string`) de ponta a ponta; escrita atômica em `SDL_GetPrefPath`; toque sem mouse sintético;
gamepad com hotplug, *deadzone* e cursor virtual; ciclo de vida num *event watch*; teclado
virtual só sob demanda; áudio fora do `SDL_Init` até existir módulo; arquivos opcionais
encontrados abrindo pelo SDL (APK). Viewport lógica fixa com letterbox e texto rasterizado na
densidade de pixels da saída.

Riscos concretos antes de um primeiro build mobile:

- Não existe projeto Android/Xcode, nem `SDL_MAIN_USE_CALLBACKS` (o loop bloqueante de
  [Application.cpp:297](../src/core/Application.cpp) não serve a iOS/Web sem adaptação), nem
  *safe area*, nem orientação travada, nem botão voltar do Android.
- `writeTextAtomic` usa `std::ofstream` + `std::filesystem::rename`
  ([TextFormat.cpp:205](../src/content/TextFormat.cpp)); consoles pedem a API de armazenamento
  da plataforma (`SDL_Storage`) e nem todos têm `std::filesystem` completo. `std::filesystem::path`
  aparece nas interfaces de `content/` e até na validação de `game/SpriteClip.cpp`.
- Não há CI (removida em 14/11): Windows/MSVC nunca foi compilado e o Linux nunca foi
  exercitado. GCC 16 no macOS: sem avisos, com `-Werror` (repetido em 11/11).
- A entrada só tem ação primária: falta botão direito / toque longo / *release* (M3), que é o
  que substitui o *hover* no toque.
- O caso Android do C8 (`player.actor` dentro do APK) continua sem aparelho para conferir.
- Desde o M2 o fundo pode ser um PNG do tamanho da sala, que vai até 8192 de lado, e muitas GPUs de
  celular aceitam texturas só até 4096. Nada avisa: o `--check` não olha o tamanho do PNG (vai no
  M9, seção 5). A arte da `stage` tem no máximo 640 px de lado e não exercita isso.

### 2.3 Eficiência

**Respeitada.** Medido em Release neste Mac (para comparar no futuro, não como requisito):

| Medida | 09/11 | 10/11 |
| --- | --- | --- |
| `Game::tick` com 300 objetos animados | 0,0002 ms | 0,0005 ms |
| Alocações de heap em `Game::tick` (181 ticks andando + 600 parado) | — | **0** |
| Pathfinding por clique, sala 1280×720 | média 0,03 ms, pior 0,09 ms | média 0,02 ms, pior 0,10 ms |
| Pathfinding, sala 4096×4096 com 104 obstáculos | média 0,9 ms, pior 1,6 ms | média 0,4 ms, pior 1,4 ms |
| Pathfinding, sala 8192×8192 com 419 obstáculos | média 3,0 ms, pior 7,3 ms | média 1,9 ms, pior 5,4 ms |
| Corredor em zigue-zague 8192×8192 (caso patológico) | 400 ms | 71 ms (outro traçado, 23 paredes; ainda 4 frames num clique) |
| `Scene::pick` com 300 objetos × 600 regras | 0,09 ms | 0,10 ms |

As salas das duas medições foram geradas por sondas diferentes; a ordem de grandeza é o que
vale. A simulação não é gargalo. No render, por leitura: buffer de ordenação reaproveitado
(`thread_local`), layouts de fala e de menu em cache por revisão, cache de `TTF_Text` por linha
com chave reaproveitada, cache de texturas por arquivo que sobrevive a edições e a ir e voltar
entre duas salas, validação de clip no carregamento e checagem O(1) no desenho, VSync ligado.

Riscos que continuam (todos já tinham item):

- **PNG carregado no primeiro desenho**, de forma síncrona
  ([SpriteLibrary.cpp:54](../src/graphics/SpriteLibrary.cpp)): engasgo no primeiro frame de cada
  sala quando houver arte de verdade (M9). Com o M2 o fundo inteiro entra nessa conta; na `stage`
  são 1,3 a 2,1 ms para seis PNGs pequenos (M2-33), o que não vale para arte de tamanho real.
- **Suavização da rota é O(n²)** com `clearLine` sobre caixas grandes
  ([Navigation.cpp:198](../src/game/Navigation.cpp)) e o A* ainda chama `clearLine` por vizinho
  ([linha 176](../src/game/Navigation.cpp)); é o que explica o caso patológico (M14).
- **Picking** faz varredura dupla objetos × regras; vai rodar por tick quando houver *hover* (M3).
- ***Culling* só nas camadas** (M2-13: camada fora da tela não é desenhada nem carrega o PNG).
  Objetos continuam indo ao SDL mesmo fora da câmera, e as linhas-guia também, nas salas sem camada
  `back` (só a `stage` tem; as outras sete ainda usam o fundo procedural). Irrelevante hoje.

---

## 3. O que já foi feito

### 3.1 Bugs, dívidas e features concluídos

Todos conferidos no código nesta revisão; "teste" é o teste de regressão que falha sem a correção.

| # | O quê | Como ficou | Teste |
| --- | --- | --- | --- |
| C1 | Softlock: `wait_animation` em clip com `loop = 0` e `fps = 0` | `AnimationPlayback::finished` trata `fps <= 0` como terminado | `GameTests.cpp` |
| C2 | Fala cortada, sem quebra de linha, com deriva | resolvido pelo M1: TTF, quebra por palavras e `\n`, centralizada acima do player | `TextLayoutTests.cpp`, `testSpeechUsesTtfText` |
| C3 | BOM UTF-8 quebrava todos os formatos | removido em `TextFormat::readFile`/`readOptionalFile` | `GameTests.cpp`, `EditorTests.cpp` |
| C5 | Fala atravessava a troca de sala | `speech_.hide()` em `Scene::apply` com `resetPlayer` | `GameTests.cpp` |
| C6 | Editor com painel oculto engolia setas/Enter | `DebugEditor::onToolAction` devolve `false` nesse caso | `EditorTests.cpp` |
| C7 | `load` do editor não recarregava PNGs | callback `setArtReloader`, comando `reload` | `EditorTests.cpp`, `SpriteTests.cpp` |
| C8 | Android: `player.actor` procurado com `std::filesystem::exists` | `ActorFiles::loadOptional` abre pelo SDL | desktop testado; Android não |
| C9 | Sem driver de áudio o jogo não abria | `SDL_Init(SDL_INIT_VIDEO)` até existir `audio/` | executável headless |
| C10 | Progresso perdido em crash | `AutosavePolicy::checkpoint` em `RoomEntered` | `GameTests.cpp` (a gravação em si fica em `Application`) |
| C11 | Player "ajeitava" os pés antes de interagir já ao alcance | `Scene::approach` resolve na hora abaixo de uma célula | `GameTests.cpp` |
| C12 | Uso de item sem regra não dava resposta | resolvido pelo F4 (regras curinga) | `testWildcardRules` |
| C13 | Overflow de contador: `add_flag` somava em `int` sem limite e o save aceitava qualquer `int` (`flag.x = 2147483647` + `add_flag x 1` era overflow com sinal) | `kMaxFlagValue` (±1.000.000.000) em `game/SessionState.hpp`; `incrementFlag` soma em 64 bits e satura, `setFlag` também não guarda valor fora do limite; `SessionSnapshot::validationError` recusa flag fora dele, o que cobre `SaveFiles::parse`/`save` e `SessionState::restore`. Sem chave nova: o save continua na versão 2 | `testFlagCounterLimits` em `GameTests.cpp` (saturação nos dois sentidos por `add_flag`, extremos de `int`, snapshot e `save.slot` recusados com `Flag fora do limite de +-1000000000: x = 2147483647`); suíte limpa sob UBSan |
| C4 | Estado visual de objeto não persistia: `play_animation porta open` voltava ao clip inicial ao sair e voltar da sala e ao carregar o save | Efeito novo `set_animation <obj> <clip>` (uma entrada no `ActionCatalog`, sem método novo no `ScriptHost`): grava o clip em `ObjectStateOverride::animation` (`SessionState::setObjectAnimation`/`objectAnimation`, `SessionSnapshot::ObjectOverride::animation`) e toca. `ObjectAnimations::rebuild(room, session, previous)` parte do clip salvo, já no último quadro se ele não repete (`AnimationPlayback::finish`). `play_animation` não mudou (continua do momento). Save: chave `object.<sala>.<objeto>.animation`, `SaveFiles::currentVersion` = 3, versões 1 e 2 continuam lidas; clip que deixou de existir é ignorado | `testObjectAnimationPersists` em `GameTests.cpp` (ida e volta entre salas, `play_animation` passageiro, edição ao vivo, round-trip determinístico do save v3, leitura de v2, chave recusada em v2, clip e objeto inexistentes, snapshot inválido); round-trip do catálogo em `EditorTests.cpp` |
| D1 | Desenho de debug em produção | rota, destino, painel técnico e dica em `debug/`, atrás de `DebugViews` (`show <visão> <0\|1>`) | `testGameFrameHasNoDebugDrawing`, `EditorTests.cpp`; o resto saiu no D10 |
| D2 | Sem VSync | `SDL_SetRenderVSync`, limitador como reserva, sem render com a janela oculta | executável headless |
| D3 | `Game::session()` mutável | só leitura; `Game::changeSession(função)` reconstrói a navegação | `testSessionCommandKeepsNavigation` |
| D4 | Documentação defasada | corrigida; relatórios antigos em `docs/historico/` | — (defasou de novo; ver D9) |
| D5 | Avisos estritos | `POINTCLICK_WARNINGS` em todos os targets; zero avisos no clang (repetido nesta revisão) e no GCC 16.2 (conferido antes, não repetido) | build |
| D6 | `Room.cpp` incluía `Player.hpp` | `game/PlayerClips.hpp` + regra em `CheckLayerIncludes.cmake` | `pointclick_layer_includes` |
| D7 | Gravação de sala ruidosa (`53.3333321`) | `TextFormat::number` (decimal mais curto que relê igual) | `GameTests.cpp`, `EditorTests.cpp` |
| D8 | Ponteiro preso fora da janela | `SDL_EVENT_WINDOW_MOUSE_LEAVE` | `EditorTests.cpp` |
| D9 | Documentação defasada (de novo) | `ARCHITECTURE.md`: gatilho com curingas, condições e efeitos por família com exemplos e ponteiro para a tabela do `GAME_DESIGN.md` e para `game/ActionCatalog.cpp` (o catálogo não é mais copiado), `ArgType` descrito por referência ao header, ordem das regras por especificidade (`wildcardLevel`, `findMatchingRule`); `README.md` apresenta a engine em vez de "protótipo" | — (documentação) |
| D10 | Base de colisão desenhada em produção | `EntityRenderer::drawObject` perdeu o preenchimento vermelho e o parâmetro `solidOverride`; o placeholder (retângulo na cor do objeto + contorno) continua para objeto sem clip (o M2 o manteve; área invisível é `[hotspot]`), e a base só aparece no contorno do `DebugOverlay`, com o editor ativo | `testGameFrameHasNoDebugDrawing` (objeto sólido sem sprite: a cor da base não aparece no frame e o centro da base tem a cor do objeto) |
| D11 | `--no-save` ainda mexia no disco (save recusado virava `.bad`) | `SaveFiles::resume` recebe `RefusedSave` (`quarantine` ou `keep`), sem valor padrão; `Application::resumeSavedGame` passa `keep` com `--no-save` e usa o mesmo valor na quarentena que ele próprio faz; o log diz o que aconteceu com o arquivo | `testBadSaveFiles` em `GameTests.cpp` (os dois modos: arquivo intacto byte a byte e sem `.bad` com `keep`; renomeado com `quarantine`); executável headless nos dois modos |
| D12 | Erros de sala sem linha (`Room::validationError` só era conferido no fim de `RoomFiles::load`) | `Room::validationIssue` devolve `RoomValidationIssue` (mensagem, sujeito sala/spawn/objeto, posição, campo) e continua sendo a única fonte das regras; `validationError()` é a mensagem dela. `RoomFiles::load` guarda a linha de cada cabeçalho `[object]`/`[spawn]` e de cada chave e prefixa `Linha N:` com a chave que alimentou o erro (`bounds`, `collision`, `animation.initial`, `feet`) ou, sem ela, o cabeçalho; ID inválido ou repetido é recusado no próprio cabeçalho; `Spawn sem feet` também ganhou a linha. Textos iguais, sem chave nova. Erros da sala como um todo continuam sem linha | `testRoomObjectErrorsCarryLines` e os casos de `[spawn]` em `testRoomSpawnFilesAndTransitions` (`EditorTests.cpp`) |
| F1 | Opções `--new-game`, `--no-save`, `--room <id> [spawn]`, `--check` | `core/CommandLine` (sem SDL) + `content/ContentCheck` | `CommandLineTests.cpp`, `pointclick_check_*` |
| F2 | Sem comandos de sessão no editor: a regra `[use_item brass_key red_box]` dos assets não podia ser disparada no jogo (não há UI de inventário), e cada comando novo exigia mexer na cadeia de `if` de `DebugEditor::submit` e no texto fixo de `DebugOverlay.cpp` | **`CommandCatalog`** (`debug/CommandCatalog.*`, 2.1): `CommandDescriptor{nome, uso, descrição, função}`; os 12 comandos antigos migraram sem mudar comportamento nem texto de erro (o "Use: show route\|diagnostics\|hint 0/1" agora sai de `kViewSwitches`); `help` (lista + uma linha "uso -- descrição" por comando), `help <comando>` e a lista do painel saem da tabela. **`CommandConsole`** (`debug/CommandConsole.*`) guarda o estado das ferramentas (biblioteca, recarga de arte, `undo`/`reset`, `DebugViews`, sala do `newgame`) e executa uma linha → `CommandResult{ok, output}`, sem UI; o `DebugEditor` virou só entrada e hit-test. **Comandos de sessão**, todos por `Game::changeSession` ou por intenção do `Game`: `flag <id> <n>` (recusa fora de ±1.000.000.000, sem saturar em silêncio; `0` apaga), `give`/`take <item>`, `showobj`/`hideobj <sala.objeto\|objeto>` (nomes espelham `show_object`/`hide_object`, porque `show` já é das visões; outra sala é conferida no arquivo), `use <item> <obj>` (`Game::useItemOnObject`, curingas incluídos), `goto <sala> [spawn]` (`Game::requestRoomChange` → `RoomChangeRequested`, o caminho do `change_room`), `newgame` (`Game::startNewGame`: cancela sequência e diálogo, zera a sessão e pede a sala inicial, `first` ou a do `--room`), `state` (sala, flags e overrides ordenados, itens na ordem do inventário, escolhas de diálogo). **Headless:** `--exec "<comando>"` e `--exec-file <arquivo>` (repetíveis, em ordem; parsing em `core/CommandLine`, só com `POINTCLICK_TOOLS`) rodam em `debug/CommandScript` um jogo novo que nunca lê nem grava o save, assentam a simulação a 60 Hz após cada comando, imprimem `> comando`, resposta (`erro: ` nas falhas), `fala:` e `sala:`, e saem com 1 se algum comando falhar. A carga de sala de um `RoomChangeRequested` virou `enterRoom` (`content/RoomLibrary`), usada pelo `Application` e pelo headless. Formatos e save (versão 3) não mudaram | `testCommandCatalogHelp`, `testPanelTextRows`, `testFlagCommand`, `testItemCommands`, `testObjectVisibilityCommands`, `testUseCommand`, `testGotoCommandKeepsSession`, `testGotoCommandSpawn`, `testNewGameCommand`, `testStateCommand` (`EditorTests.cpp`); `testNewGameAndRoomRequests` (`GameTests.cpp`, roda também na loja); `testParseExecOptions`, `testExecUsesBrassKeyOnShippedRedBox`, `testExecReportsFailures`, `testExecFile` (`CommandLineTests.cpp`); `pointclick_exec_assets`, `pointclick_exec_assets_report` e `pointclick_exec_failure` no `ctest`; binário da loja sem nenhum símbolo de `debug/` e recusando `--exec` |
| F3 | Os assets não exercitavam em jogo real `change_room`, `[spawn]`, câmera, sprites de objeto, `walk_to`, `wait`, `wait_animation`, curingas, contadores, `face` nem `flip_x` | **Playgrounds** (seção 8), todos em `assets/rooms/`: `first` ↔ `gallery` ganharam uma porta de ida e volta com `[spawn from_first]`/`[spawn from_gallery]`; `wide` (2560, `[spawn west\|east]`), `door` (clips por PNG, `set_animation`, `flip_x`), `lever` (sequência longa), `talk` (`.dlg` com `once`/`goto`/condições/`change_room`) e `items` (pegar, usar, curingas, contadores). Os formatos e o save (versão 3) não mudaram. **Arte sintética**: `scripts/make_playground_art.py` gera `assets/sprites/playground/*.png` (quadrados e uma faixa assimétrica de dobradiça, em Python puro, deflate sem compressão: os mesmos bytes em qualquer máquina); `--check` compara com o disco. **`WalkthroughDriver`** (`tests/support/WalkthroughDriver.*`, linka só `content` + `game`): joga os arquivos reais com relógio simulado (tick de 1/60 s, sem `sleep`), faz o que o `Application` faz em volta do `Game` (sala nova como `--room <sala> [spawn]`, `RoomChangeRequested` → `enterRoom`, `AutosavePolicy` em `RoomEntered`/`CutsceneEnded`, save e retomada pelo mesmo `SaveFiles`) e oferece passos (`click`, `clickObject`, `use`, `choose`, `advance`, `settle`, `waitForChoice`, `saveAndResume`, `goTo`...) e verificações; uma falha lança `WalkthroughFailure` com o passo, o obtido contra o esperado, o estado e os passos anteriores. Um caso por sala em `tests/WalkthroughTests.cpp`, mais o `flip_x` em pixels (`testDoorPlaygroundFlipPixels`, `SpriteTests.cpp`). `ctest` novos: `pointclick_walkthrough_tests`, `pointclick_exec_room_spawn` (+ `_report`, + `_unknown_spawn`), `pointclick_check_assets_no_warnings`, `pointclick_playground_art` | `testWalkthroughFirstAndGallery`, `testWalkthroughWideCamera`, `testWalkthroughDoorAnimations`, `testWalkthroughLeverCutscene`, `testWalkthroughTalkDialogue`, `testWalkthroughItemsWildcardsAndCounters`, `testWalkthroughIsDeterministic`, `testWalkthroughReportsFailures`, `testDoorPlaygroundFlipPixels`; mutação conferida (um `flip_x` trocado falha no percurso e nos pixels) |
| F4 | Regras curinga (`[interact *]`, `[use_item * obj]`, `[use_item item *]`, `[use_item * *]`) | ordem fixa por especificidade em `findMatchingRule` | `testWildcardRules`, round-trip em `EditorTests.cpp` |
| F5 | Contadores: `add_flag`, `flag_at_least`, `flag_equals` | três entradas no catálogo + `ArgType::integer` | `testFlagCounters`; limite no C13 |
| F6 | `face <direção>` | `ScriptHost::facePlayer` + `ArgType::facing` | `testFaceDirection` |
| F7 | `flip_x` nos clips | campo em `SpriteClip`/`SpriteFields`, XOR com o chamador | pixels em `SpriteTests.cpp`, round-trip |
| F8 | Arte ausente só aparecia em jogo (quadriculado roxo, fonte de debug) | Continua não sendo erro: a sala carrega e o jogo roda. `clipFitsImage`/`spriteSheetColumns` viraram funções puras em `game/SpriteClip` (o `SpriteLibrary` usa as mesmas). `content/ArtCheck` lê só o cabeçalho do PNG por `SDL_IOStream` (cache por arquivo na chamada) e devolve avisos: PNG ausente ou ilegível, corte que não cabe, clip sem arquivo, fonte ausente (lista vinda de `FontLibrary::files`, injetada). `Application::logArtWarnings` registra cada aviso uma vez por execução ao carregar a sala; `--check` imprime `aviso: <sala>: <arquivo>: <motivo>`, conta no resumo e **não** muda o código de saída | `testArtWarnings` e `testRoomWithMissingArtStillRuns` (`SpriteTests.cpp`, frame headless com o quadriculado), `testCheckWarnsAboutMissingArt` (`CommandLineTests.cpp`), `pointclick_check_missing_art` (sai 0) e `pointclick_check_missing_art_report` no `ctest`, fixture `tests/fixtures/missing_art` |
| F9 | Uma sala não conseguia declarar um objeto escondido: `show_object` existia, mas só revelava o que um `hide_object` tinha escondido antes | Chave opcional `visible = 0\|1` em `[object]` e `[hotspot]` (`SceneObject::visible` + uma entrada em `ObjectFields`), gravada só quando é `0`. `SessionState::isObjectVisible` recebe o objeto e devolve o override ou a definição; as condições passaram a receber a `Room`, para `object_visible`/`object_hidden` responderem certo sem override. Save na versão 3: só o override de `show_object` é gravado, como antes | `testObjectVisibleFiles` (`EditorTests.cpp`), `testObjectStartsHidden` (`GameTests.cpp`: desenho lógico, colisão, clique, condições, troca de sala, edição ao vivo, save), a gema de `items` em `testWalkthroughItemsWildcardsAndCounters`, pixels em `testUiPainterLayers`; vocabulário no fuzz |
| D13 | Cada UI nova virava um parâmetro de `Renderer::render` (já eram dois: o menu e o `InputSystem` do cursor) | `graphics/UiPainter` + `Renderer::addUi(UiLayer, painter)`: `hud` → `menu` → overlays das ferramentas → `cursor`. `DialogueMenuRenderer` e `GamepadCursorRenderer` migraram; `render(game, interpolação)` não conhece mais nenhuma UI | `testUiPainterLayers` (`SpriteTests.cpp`: ordem por camada, não por registro). Quadros iguais aos de `5c2d178` por uma sonda fora do projeto (hash de todos os pixels): 364 das sete salas antigas e 5 com menu de diálogo e cursor do controle |
| M17 | Qualidade (parcial): testes sem nome de caso, sem CI, fuzz só à mão | **doctest** 2.4.12 por CPM com hash fixo (`POINTCLICK_DOCTEST_VERSION`, só com `BUILD_TESTING`); os cinco executáveis viraram 62 `TEST_CASE` com os nomes das funções e 1.319 `REQUIRE` (mesma contagem dos `assert`), `main` único em `pointclick_test_main`, mesmo link por camada, um `add_test` por executável, filtros do doctest. Cada caso cria a própria pasta (`tests/support/TempDirectory.hpp`); `SpriteTests` tinha dois casos que dependiam do `sheet.png` deixado por outro (agora `writeSheetPng`). **CI** em `.github/workflows/ci.yml`: macOS (AppleClang), Linux (clang, gcc), Windows (MSVC, gerador padrão), Linux ASan + UBSan (preset `asan`) e Linux Release sem ferramentas (preset `store`); cada job roda os presets, o `ctest` e `pointclick --rooms assets/rooms --check`, com cache do CPM e ccache; `POINTCLICK_WARNINGS_AS_ERRORS` ligado fora do Windows. **Fuzz**: `pointclick_parser_fuzz` (`POINTCLICK_ENABLE_FUZZ`, fora do `ctest`), laço determinístico que muta os assets e sementes com inteiros com sinal, `face`, curingas, `flip_x`, `set_animation` e o save v3. `src/` não mudou | Falha proposital em `testFlagCounters` relatada com caso, linha e valores (`REQUIRE( 0 == 42 )`); cada um dos 62 casos passa sozinho e em ordem aleatória; `ctest` 10/10 em debug, ASan + UBSan e GCC 16 com `-Werror`, 9/9 na loja (clang e GCC), também com SDL3/SDL3_ttf compilados pelo CPM; fuzz com 360.018 entradas (sementes 20261111 e 7) sem crash nem relatório. **Não provado:** Windows/MSVC e Linux (3.3). O workflow do GitHub Actions foi removido em 14/11/2026 e nunca chegou a rodar |
| M1 | Texto de verdade (parcial) | SDL3_ttf, `FontLibrary`, `TextRenderer`, `ui/TextLayout`, `ui/SpeechLayout`, `DialogueMenu` medindo o texto real | `TextLayoutTests.cpp`, `SpriteTests.cpp`; resto na seção 5 |
| M2 | A sala era só cor chapada + guias, e objeto sem clip virava um retângulo colorido: não havia fundo pintado nem área clicável invisível | **Camadas** `[layer <id>]` (`game/RoomLayer`, `graphics/LayerRenderer`): imagem com o corte de `SpriteClip`, `plane = back\|front`, `position`, `size` (ausente = a sala), `scroll_factor` de 0 a 4 por eixo; só visual, fora do picking, da colisão e da profundidade. O fundo procedural só desenha em sala sem camada `back`. **Hotspots** `[hotspot <id>]`: um `SceneObject` que não desenha e recusa arte; regras, `set_solid`, `walk_to` e save valem sem código novo. **`baseline`** por objeto: `SceneObject::depth()` serve ao desenho, ao picking e ao ponto de chegada. **`content/ObjectFields`** tirou os campos escalares do objeto da cadeia de `if` (2.1). **Ferramentas:** `show hotspots`, `show layers`, `layers`, paralaxe ajustável no painel (`debug/EditorParameters`), `--screenshot`; o `--check` avisa camada sem PNG, fundo que não cobre a tela e hotspot sem regra. **Playground** `stage`. Save na versão 3. Detalhe por tarefa em [`ROADMAP_M2.md`](ROADMAP_M2.md) (histórico) | Formato e validação: `testRoomLayerFiles`, `testLayerValidation`, `testHotspotFiles`, `testObjectBaselineFiles`, `testObjectFieldsRoundTripAssets`, `testRoomsWithoutLayersSaveUnchanged`; jogo: `testBaselinePickingAndApproach`, `testHotspotGameplay`, `testWalkthroughStage`; pixels: `testBackdropPixelsWithoutLayers`, `testBackLayerReplacesBackdrop`, `testLayerParallaxPixels`, `testFrontLayerOverPlayer`, `testLayerCulling`, `testStagePixels`; `pointclick_exec_layers*`, `pointclick_exec_stage_layers*` e `pointclick_check_hotspot_rules*` no `ctest`. Janela real em 3.3. Salas antigas: 364 quadros das sete salas (todas as entradas, com cliques e caminhada), gerados com o código de antes do M2 e com o atual por uma sonda fora do projeto, idênticos (hash de todos os pixels) |

### 3.2 Estado dos testes

128 `TEST_CASE` do doctest em seis executáveis (`pointclick_tests` 40 casos,
`pointclick_walkthrough_tests` 9, `pointclick_sprite_tests` 20, `pointclick_text_tests` 7,
`pointclick_cli_tests` 12, `pointclick_editor_tests` 40), contados com `--count` em 25/12/2026, mais
21 testes de linha de comando/camadas/arte no `ctest` (os dez `pointclick_exec_*` só com
ferramentas): 27 entradas. Na loja são 83 casos em cinco executáveis e 16 entradas. Os quatro
executáveis sem laços de pixels somam cerca de 3.300 `REQUIRE` (227 nos percursos). Uma falha nomeia
o caso, o arquivo e a linha e os outros casos continuam; cada caso roda sozinho (`--test-case=`) e
em ordem aleatória (`--order-by=rand`). Na contagem de 11/11 (1.319 verificações, antes do F2), 234
tinham `&&`/`||` e ficam entre parênteses duplos: o relatório delas mostra a expressão, não os
valores dos dois lados. Os laços de pixels dos testes gráficos passam por `REQUIRE` (cerca de 29
milhões de verificações por execução, em `pointclick_sprite_tests` e `pointclick_editor_tests`), e o
`ctest` leva ~9 s em debug e ~22 s sob ASan. Desde o F3 os **assets reais são jogados**: os
percursos clicam, andam e conversam nas salas de `assets/rooms` (um caso por sala), em vez de só
provar que carregam (`pointclick_check_assets`).

### 3.3 Verificações em aberto dos itens concluídos

Tudo aqui depende de uma janela com GPU, de outra plataforma ou de um asset que ainda não existe:

- ~~**VSync** (D2) numa janela com GPU real~~ ✅ 25/12/2026 (M2-33, só macOS/Metal a 60 Hz; tela de
  120 Hz ou outro sistema seguem sem prova).
- **`flip_x`** (F7) numa janela com GPU real. Já é provado em pixels no renderer de software (F3,
  porta gêmea); falta só a GPU.
- **Sala `stage`** (M2-33): conferida numa janela real em 25/12/2026, num MacBook com M5 (macOS
  27.3.1, SDL 3.4.20, tela interna a 60 Hz, janela de 1280×720 com densidade 2, `renderer=metal`),
  build `debug`, com uma cópia dos assets e `--new-game --no-save`. O executável rodou dentro de um
  `.app` temporário, exigência do controle de tela.
  - **Visto pelo usuário, em movimento:** de ponta a ponta e de volta, nenhuma costura nem borda
    vazia; céu mais lento que as colinas, colinas mais lentas que o chão, folhagem mais rápida;
    movimento suave, inclusive com a câmera parando.
  - **Visto pelo Claude, em capturas da janela:** bordas cobertas nas duas pontas; player atrás do
    fuste do pilar e na frente abaixo da base; folhagem cobrindo o player; clique na janela pintada
    (anda e fala) e no pilar; rota desviando da cerca por baixo; `show hotspots 1`/`0` e
    `show layers 1` alinhados com a arte; `stage_hills.png` renomeado na cópia: quadriculado roxo,
    aviso no log e o jogo segue; ajuste da paralaxe pelo painel.
  - **Medido** com uma biblioteca de interposição fora do projeto (`SDL_LoadPNG`,
    `SDL_CreateTextureFromSurface`, `SDL_RenderPresent`; nada ficou no código): os seis PNGs do
    primeiro quadro custam 1,3 a 2,1 ms, carga e textura somadas, em três aberturas. Rolando a
    sala, 1.200 quadros com média de 16,68 ms e um de 33 ms.
  - **Em aberto:** uma pausa única de 34 a 46 ms logo depois do primeiro ou do segundo quadro, em
    todas as aberturas, sem carga de PNG nela; a causa não foi investigada. Não conferidos: tela
    cheia, outros tamanhos de janela, tela de 120 Hz, outro sistema, e o engasgo com PNGs de
    tamanho real (M9).
- **Android** (C8): leitura do `player.actor`, das fontes e dos PNGs de dentro do APK.
- ~~**CI no GitHub Actions** (M17)~~ **Removida em 14/11/2026** (o workflow nunca rodou: conta
  bloqueada por billing, e o serviço é pago). Os riscos que ela existia para provar continuam
  abertos e só se fecham compilando nas plataformas, à mão:
  - **Windows/MSVC** (D5): `/W4 /permissive-` nunca foi compilado, nem o doctest e o SDL3 +
    SDL3_ttf + FreeType do CPM com o gerador do Visual Studio. O FreeType vem de
    `download.savannah.gnu.org`, que costuma oscilar.
  - **Linux**: nunca compilado (aqui só GCC 16 e AppleClang); os testes gráficos sem display
    (driver `dummy` + renderer de software, provado só no macOS); LeakSanitizer, que no Linux vem
    ligado com o ASan e no macOS não existe; pacotes `-dev` para o SDL3 do CPM.
- ~~**`--room <sala> <spawn>`** (F1) com um spawn válido~~ ✅ F3: os assets têm `[spawn]`; o
  percurso começa num spawn (`WalkthroughDriver("wide", "east")`, o mesmo caminho do
  `Application::startGameplay`) e o `ctest` roda o executável (`--room gallery from_first --exec
  state`, e um spawn inexistente sai ≠ 0). O que continua sem prova é o caminho do `Application`
  numa janela.
- **Autosave de saída com `--no-save`** (F1): o SIGINT não encerra o jogo com o driver `dummy`.
- **Avisos de arte** (F8) no Android: a leitura do cabeçalho do PNG usa `SDL_IOStream`, mas só
  foi exercitada no desktop; o log de `Application::logArtWarnings` não tem teste (só a função
  de `content/` que ele chama).
- **`set_animation`** (C4) numa janela real. ~~Num playground com porta~~ ✅ F3: a sala `door` é
  jogada de ponta a ponta (ida e volta entre salas e o save versão 3).
- **Fuzz dos parsers** (M17; vocabulário do M2 desde a M2-36, repetido em 25/12/2026): roda à mão no
  macOS; nunca rodou em outro compilador.
- **Comandos de sessão** (F2): conferidos numa janela real (macOS, Metal) em 13/11: painel com
  `help` e `state`, `goto gallery` e `newgame` passando por `Application::processGameEvents`
  (sala trocada, progresso mantido / zerado, `red_box` sólida de novo) e `use brass_key red_box`
  rodando a regra pelo loop do jogo. O teste achou e corrigiu o status cortado em silêncio
  (`wrapPanelText`, `testPanelTextRows`). `newgame` com o autosave ligado também foi conferido
  (save real copiado antes e restaurado byte a byte depois): retomando uma partida na `gallery`, o
  `newgame` regravou o `save.slot` no `RoomEntered` com `room = first`, os pés no início e nenhuma
  flag ou item. O `undo`/`reset` depois de um `goto` foi corrigido em 13/11: o `CommandConsole`
  compara `Scene::roomRevision` a cada comando e, se outro carregador trocou a sala (`goto`,
  `change_room`, `newgame`), recomeça o histórico (`reset` passa a ser a sala recém-carregada e o
  `undo` esvazia), sem acoplar ao `Application` e valendo também no `--exec`
  (`testUndoAndResetFollowARoomChange`). O relatório do `--exec` sai em UTF-8 (falas com acento): no
  console do Windows depende da página de código.

---

## 4. Curto prazo (horas a dias)

### 4.1 Bugs confirmados

Nenhum em aberto (C4 foi concluído; seção 3.1).

### 4.2 Dívidas e higiene

Nenhuma em aberto (D12 foi concluído; seção 3.1).

### 4.3 Features pequenas de alto valor

Nenhuma em aberto (F3 e F9 foram concluídos; seção 3.1). O `maze` do playground fica para o M14.

### 4.4 Ordem sugerida

1. ~~Empurrar o M17 e olhar a primeira execução da CI~~ ✗ descartado em 14/11/2026: a CI foi
   removida (o GitHub Actions é pago e não serve ao fluxo). Windows/MSVC e Linux ficam na lista
   3.3, para conferir à mão quando houver máquina.
2. ~~F2 com o `CommandCatalog`~~ ✅ (seção 3.1).
3. ~~F3, para as mecânicas prontas terem prova em jogo real~~ ✅ (seção 3.1): o teste de percurso
   roda no `ctest` local.
4. ~~M2~~ ✅ (seção 3.1). **Próximo: M3** ([plano](ROADMAP_M3.md)), que não depende de mais
   nada; depois o M4.

---

## 5. Médio prazo (semanas)

Ordem sugerida: M3–M6 (o núcleo de um point & click), começando pelo M3, depois o resto. O M2 está
pronto; as sobras dele não bloqueiam nada.

- **M1 — Texto de verdade: o que falta.** (O grosso está feito, seção 3.1.) **Orador:**
  `FontRole::speaker` e `SpeechLayout` já desenham o nome acima da fala, mas
  `FloatingText::speaker()` está sempre vazio: falta `say <texto> [orador]` (ou
  `say_as <ator> <texto>`) no `ActionCatalog`, `ScriptHost::say` com orador e
  `LineSpoken{speaker, text}`. É mudança de formato do `.rules`/`.dlg` e casa melhor com M7
  (atores/NPCs), que dá o ID do falante e a âncora da fala sobre ele em vez do player.
  **Menu longo:** um menu de diálogo com opções suficientes para passar da altura da tela não
  rola; o painel para na margem de cima e as últimas linhas saem da tela
  ([DialogueMenu.cpp:36](../src/ui/DialogueMenu.cpp)). **Fala longa:** some em 10 s, porque
  `FloatingText::readingSeconds` (1 s + 0,06 s por caractere) para em `kLifetimeSeconds`: a partir de
  150 caracteres o tempo de leitura não cresce mais. Tirar o teto para `say` (o clique já avança quem
  lê rápido), com um caso de 150, 300 e 600 caracteres; a velocidade ajustável fica no M12.
- **M2 — Fundo e camadas: o que sobrou.** (O grosso está feito, seção 3.1.) Nenhum começou:
  - **`show_layer`/`hide_layer` por script:** a visibilidade da camada é progresso, então exige campo
    novo em `SessionState` e **save versão 4**. Hoje só objetos com sprite aparecem e somem.
  - **Hotspot poligonal:** hoje só retângulo (`bounds`). Decidir no fechamento do M3, quando o rótulo mostrar onde
    o retângulo incomoda.
  - **Camada animada** (M2-14): `image.frames`/`fps`/`loop` são aceitas, mas a camada mostra sempre o
    primeiro quadro; falta um relógio de sala em `Scene`, fora do save.
  - **`repeat_x`** (M2-15): imagem lado a lado para céus e chãos longos; chave nova no `.room`.
  - O aviso de PNG acima de 4096 px, previsto no M2 e nunca feito, foi para o M9.
- **M3 — Verbos, hover e cursor.** *Em andamento (2 de 8).* Depende de M1, D1 e M2, todos prontos. Plano em 8
  tarefas, cada uma fechada em si, e decisões em [`ROADMAP_M3.md`](ROADMAP_M3.md): `TriggerCatalog` e o verbo `look`, ação
  secundária (botão direito, toque longo), objeto apontado com rótulo e cursor, e `name`,
  `approach` e `facing` por objeto. `talk` e `pick_up` ficam de fora: sem um jeito próprio de
  dispará-los seriam sinônimos de `interact`, e com o catálogo cada um custa uma entrada.
- **M4 — Inventário.** Catálogo `assets/items.items` (nome, ícone, descrição), `ui/InventoryPanel`
  como `ViewportUiConsumer`, item selecionado no cursor, gatilho `[combine <a> <b>]`, eventos
  `ItemAdded`/`ItemRemoved`. A API do domínio (`useItemOnObject`, `useItemAt`) já existe.
  Depende do M3 (*hover* e cursor, onde o item selecionado aparece); o registro de UIs está pronto
  (D13). É a primeira UI aberta fora de cutscene, então também decide o que a ação secundária faz sobre
  ela (no M3 só o painel do editor a barra).
- **M5 — Gatilhos de sala.** **Primeiro, unificar a troca de sala:** pegar o último
  `RoomChangeRequested`, validar os IDs, `loadBundle` e `enterRoom` está escrito três vezes, em
  `Application::processGameEvents`, `CommandScript::processEvents` e
  `WalkthroughDriver::processEvents`. Levar isso para uma função em `content/`, ao lado de
  `enterRoom`, deixando em cada chamador só o que é dele (log e autosave, saída do `--exec`, falha do
  teste); sem isso o `[on_exit]` e as duas fases do M9 teriam de entrar em três lugares. Depois:
  `[on_enter]`, `[on_first_enter]`, `[on_exit]`, zonas
  (`[zone <id>]` + `[enter_zone <id>]`) e temporizadores, todos no mesmo `ScriptRunner`. Com
  scripts que rodam enquanto o player anda, passa a valer **revalidar a rota em curso** quando a
  colisão muda. O defeito já existe: `Scene::refreshNavigation` só reposiciona quem ficou dentro de
  um obstáculo e o `Player` mantém a rota antiga, então ele **atravessa um objeto que vira sólido no
  meio da caminhada**. Reproduzido pelo editor (`Game::changeSession`); no jogo normal só numa
  combinação rara, não testada. Correção: em `refreshNavigation`, se algum trecho da rota deixou de
  ser livre, replanejar até o mesmo destino (e manter a interação pendente, ou cancelá-la se ficou
  fora de alcance), com teste que solidifica um objeto à frente do player andando.
- **M6 — Scripts mais expressivos.** Sequências nomeadas (`[sequence <id>]` + `run <id>`);
  `global.rules` para regras compartilhadas; referência a objeto de outra sala
  (`hide_object sala.objeto`); **cutscene pulável** (Esc avança `say`/`wait`/`walk_to` até o
  fim); sequências em segundo plano; aviso de validação para nó de diálogo sem caminho de saída.
  **`wait` não pode ser pulado:** o clique em cutscene só esconde a fala (`Game::onClick`), então
  `wait 30` prende o jogador 30 s mesmo clicando, e o teto é 3600. Resolver junto com a cutscene
  pulável: decidir se o clique também encerra o `wait` ou se só o pulo da sequência inteira faz isso.
- **M7 — Atores e NPCs.** Definição `Actor` (clips, tamanho, velocidades) fora de `Room`;
  `[actor <id>]` na sala; `Player` vira "o ator controlado"; ações `walk_actor`, `say <ator>`,
  animação de fala; atores entram na ordenação por profundidade e no picking. Manter a leitura
  das chaves `player.*` antigas do `.room`.
- **M8 — Áudio.** `src/audio/AudioSystem` consumindo `GameEvent` (`SoundRequested`,
  `MusicRequested`), ações `play_sound`, `play_music`, `stop_music`; pausa em background;
  volumes nas configurações. Target novo `pointclick_audio`, dependendo só de `game`; o
  subsistema de áudio é iniciado à parte e o jogo segue sem som se falhar (C9).
- **M9 — Transições.** *Fade* como estado temporizado em `graphics/`; a troca de sala passa a ter
  duas fases (escurece → carrega → clareia) com a entrada bloqueada; pré-carregar as texturas da
  sala em `RoomEntered`, durante o escuro. Depende da troca de sala unificada (primeiro passo do M5;
  se o M9 vier antes, ela vem com ele). Junto com a carga: **`aviso:` no `--check` para PNG acima de
  4096 px de lado** (camada, objeto e ator), previsto no M2 e não feito. O `ArtCheck` já lê o
  cabeçalho do PNG.
- **M10 — Manifesto e configuração do app.** `assets/game.manifest` (título, organização e nome
  para a pasta de saves, sala inicial, lista de salas, idiomas). Hoje estão fixos no código
  `first.room` (`RoomLibrary::startRoomFile`), "Point & Click"
  ([Application.cpp:242](../src/core/Application.cpp)) e `SaveFiles::organization/application`.
  Validação cruzada de tudo no boot em builds de desenvolvimento (e no `--check`); o manifesto
  também tira do `ContentCheck` a listagem da pasta com `std::filesystem`.
- **M11 — Entrada.** Tabela de *bindings* remapeável (hoje são dois `switch` em
  `InputSystem::translateEvent`), repetição no D-pad, ciclo entre hotspots com *snap* no
  gamepad.
- **M12 — Menus e configurações.** Pausa, slots de save com salvar/carregar manual, arquivo de
  configurações no *pref path* (volume, tela cheia, idioma, velocidade do texto), alternar tela
  cheia. O registro de UIs de que dependia está pronto (D13).
- **M13 — Localização.** `@chave` em `say` e nos textos de escolha, `text/<idioma>.strings`,
  chaves ausentes acusadas no carregamento.
- **M14 — Navegação.** Limitar a suavização (parar no primeiro candidato bloqueado ou limitar o
  alcance) e usar só a regra de quina dentro do A*/BFS; ponto caminhável mais próximo
  considerando alcance (`Scene::findNearestWalkable` varre a grade inteira); área caminhável
  por polígonos ou máscara PNG rasterizada na mesma grade.
- **M15 — Save.** Backup `save.slot.bak` antes de substituir, metadados (data, tempo de jogo,
  sala), slots; manter a regra "chave nova = versão + 1".
- **M16 — Editor.** Arrastar objetos com o mouse; criar/remover objetos, spawns e hotspots;
  overlays por flag (grade de navegação e pontos de aproximação; hotspots e camadas já têm, em
  `DebugViews`); recarga automática de `.rules`/`.dlg` ao salvar o arquivo; histórico de comandos; o
  `save` do editor descarta os comentários do designer no `.room`; comando genérico para os campos de
  objeto (`name`, `approach`, `facing`, `baseline`, `visible`) lendo a tabela do `ObjectFields`.
- **M17 — Qualidade (o que sobrou).** doctest, presets `asan`/`store` e o fuzz como target
  estão prontos (seção 3.1); a CI hospedada foi **removida** em 14/11/2026 e não é mais
  exigência. Falta: (1) conferir à mão, quando houver máquina, Windows/MSVC e Linux (riscos na
  seção 3.3); (2) teste de **frame de referência** (comparar um frame headless com uma imagem
  guardada); (3) trocar por comparações simples as 234 verificações compostas, para o relatório
  mostrar os valores, e tirar os laços de pixels do `REQUIRE` se o tempo sob ASan incomodar.

---

## 6. Longo prazo (meses)

- **L1 — Engine como base reutilizável.** É o que o objetivo do projeto pede e hoje não existe:
  a engine é um executável + uma pasta de assets. Passos: separar `engine/` de `playground/`
  (assets e salas de teste); exportar targets CMake (`pointclick::engine`) para um jogo consumir
  por `FetchContent`/`add_subdirectory`; **catálogos registráveis** (ações, condições, gatilhos,
  comandos do editor) para o jogo acrescentar vocabulário sem editar a engine; `Application`
  configurável (`AppConfig` + pontos de registro de UI, overlays e consumidores de evento);
  projeto-modelo de jogo; versionamento dos formatos de conteúdo; guia "como criar um jogo".
  Jogos só de dados continuam possíveis apontando o binário para outra pasta de assets.
- **L2 — Plataformas.** `SDL_MAIN_USE_CALLBACKS` (`Application` já separa `initialize`,
  `processEvents` e `shutdown`; falta extrair uma iteração do `mainLoop`); projeto Android
  (assets no APK, orientação, botão voltar, ciclo de vida em aparelho); projeto iOS
  (*safe area*); Web/Emscripten (saves em IDBFS); consoles. Matriz de aparelhos de teste.
- **L3 — Abstração de I/O.** `content/AssetLocator` + `SDL_Storage` (título para leitura,
  usuário para escrita) no lugar de `std::filesystem` e `std::ofstream`; pacotes de assets;
  carregamento assíncrono com tela de carregamento.
- **L4 — Render.** Atlas de texturas, *render targets* para transições e efeitos, tinta/luz
  ambiente por região, partículas simples, política de resolução (escala inteira opcional para
  pixel art, assets em mais de uma densidade), *culling* de objetos pela câmera (o
  das camadas já existe, M2-13).
- **L5 — Ferramentas.** Editor de salas mais completo ou pipeline de importação (Tiled,
  Aseprite); depurador de scripts (passo a passo, inspeção de flags); visualização do grafo de
  diálogo; gravação e reprodução determinística de entrada para regressão.
- **L6 — Scripting avançado.** Variáveis, expressões e blocos `if/else`; decidir se a lógica de
  jogo mais complexa fica declarativa ou vai para uma linguagem embutida atrás do `ScriptHost`.
  Adiar enquanto o catálogo der conta.
- **L7 — Recursos narrativos da engine.** Voz por linha, log de falas, legendas configuráveis,
  conquistas e telemetria como consumidores de `GameEvent` (`LineSpoken` e
  `CutsceneStarted`/`Ended` já são emitidos e ainda não têm consumidor).
- **L8 — Acessibilidade.** Escala de texto, alto contraste, destacar todos os hotspots,
  remapeamento completo.
- **L9 — Orçamento de desempenho.** Perfil em hardware fraco (tempo de boot, memória de
  texturas, bateria), render sob demanda quando nada muda, instrumentação opcional; a sonda
  desta revisão (tempos e contagem de alocações) como target de benchmark.
- **L10 — Navegação avançada.** Polígonos com *funnel*, regiões com escala própria, vários
  andares, obstáculos móveis (NPCs), máscaras de *walk-behind*.

---

## 7. Dependências entre os itens

```text
M1 texto ✅ ────────────────┬─► M3 hover/verbos (EM ANDAMENTO) ─► M4 inventário ─► M12 menus
D1 flags de debug ✅ ───────┤                           └─► M13 localização
M2 camadas/hotspots ✅ ─────┘
registro de UIs (D13) ✅ ─► M3 rótulo, M4 inventário, M12 menus
objeto escondido (F9) ✅
troca de sala unificada (1º passo do M5) ─► M5 on_exit, M9 transições
M2 (sobras): show_layer ─► save versão 4 │ hotspot poligonal ─► decidir no fechamento do M3
D3 ✅ + F2 ✅ (comandos de sessão, --exec) ─► F3 playgrounds + teste de percurso ✅ ─► ctest local (sem CI hospedada)
F8 (aviso de arte no --check) ✅ ───────────────────────────────────────┘
C4 (estado persistente de objeto) ✅ ─► M15 save
C13 (limite dos contadores) ✅ ─► add_flag em laço já não estoura o contador
M17 doctest + fuzz ✅ (CI removida) ─► conferência manual de MSVC/Linux da 3.3
M5 gatilhos ─► M6 scripts ─► M7 atores ─► orador do M1
M10 manifesto ─► L1 engine reutilizável ─► L2 plataformas ─► L3 I/O
```

## 8. Playgrounds sugeridos

Uma sala pequena por mecânica, com as regras mínimas, coberta pelo teste de percurso (F3 ✅;
`tests/WalkthroughTests.cpp`). Todas em `assets/rooms/`; `pointclick --rooms assets/rooms --room
<sala> [spawn]` abre qualquer uma.

| Sala | Exercita | Estado |
| --- | --- | --- |
| `first` ↔ `gallery` ligadas por uma porta | `change_room`, `[spawn]`, `facing`, autosave em `RoomEntered`, `--room <sala> <spawn>` | ✅ `door_gallery` ↔ `door_first`, `[spawn from_first]` / `[spawn from_gallery]` |
| `wide` (2560 de largura) | câmera suave e *clamp*, clique convertido com a câmera deslocada | ✅ `[spawn west]` / `[spawn east]` |
| `door` | objeto com sprites, `play_animation`, `wait_animation`, `flip_x`, estado persistente com `set_animation` (C4 ✅) | ✅ PNGs de `scripts/make_playground_art.py` |
| `lever` | sequência longa: `walk_to`, `face`, `wait`, `say`, modo cutscene, pular fala | ✅ |
| `maze` | obstáculos densos, destino inalcançável, custo de rota (M14) | pendente (depende do M14) |
| `talk` | diálogo com `once`, `goto`, condições, `change_room` dentro da conversa | ✅ leva a `items` (`[spawn from_talk]`) |
| `stage` (2560 de largura) | camadas `back` com paralaxe e `front`, `baseline` (pilar), hotspot decorativo e parede invisível, curinga de item | ✅ `[spawn west]` / `[spawn east]`; PNGs do mesmo script; também em pixels (`testStagePixels`) |
| `items` | pegar, usar item em objeto (`use` do F2 ✅ até existir inventário), regra curinga (F4), contadores (F5, C13), objeto que começa escondido (F9) | ✅ |
