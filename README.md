# Bomberman T3 — Duelo em tempo real

## Compilação e execução

No Windows, usando MinGW-w64:

```bash
g++ -std=c++17 -Wall -Wextra -pedantic main.cpp jogo.cpp -o bomberman.exe
bomberman.exe
```

No Linux:

```bash
g++ -std=c++17 -Wall -Wextra -pedantic main.cpp jogo.cpp -o bomberman
./bomberman
```

Os arquivos `main.cpp` e `jogo.cpp`, além de `mapa1.txt`, `mapa2.txt` e assim por diante devem estar na mesma pasta do executável. O arquivo `historico.csv` é criado automaticamente ao final de uma partida.

## Regras e controles

O jogador 1 usa `W`, `A`, `S`, `D` para se mover, `F` para colocar bomba e `G` para criar uma parede temporária à frente. O jogador 2 usa as setas, `ENTER` para colocar bomba e `SHIFT` para criar uma parede temporária à frente. `P` pausa ou retoma a partida e `ESC` abandona a partida.

As bombas explodem após 3 segundos, têm alcance de 2 células em cruz e geram chamas durante 500 ms. Cada jogador pode manter até 3 bombas ativas e até 3 paredes temporárias simultâneas. Cada parede dura 5 segundos, bloqueia jogadores e explosões, e depois desaparece. A partida possui até 3 rodadas e termina quando um jogador vence 2 rodadas ou quando as 3 rodadas terminam.

## Tabela de tempos

| Evento | Constante | Valor |
|---|---|---:|
| Ciclo do jogo | `CICLO_JOGO_MS` | 33 ms |
| Intervalo entre passos | `INTERVALO_MOVIMENTO_MS` | 150 ms |
| Pavio da bomba | `PAVIO_BOMBA_MS` | 3000 ms |
| Duração da chama | `DURACAO_CHAMA_MS` | 500 ms |
| Duração máxima da rodada | `DURACAO_RODADA_MS` | 120000 ms |

O tempo da partida salvo no histórico é acumulado a partir de `tempoJogoMs`, que não avança durante a pausa.

## Decisões de projeto das structs

- `Mapa` guarda dimensões, título, formato, matriz atual, cópia original e posições iniciais. A matriz é alocada de acordo com as dimensões lidas do arquivo.
- `Jogador` guarda nome, posição, estado de vida, vitórias, quantidade de bombas ativas e o instante permitido para o próximo passo.
- `Bomba` guarda posição, proprietário, alcance, instante em que foi colocada e se já explodiu.
- `Chama` guarda a posição e o instante em que deve desaparecer.
- `ParedeTemporaria` guarda posição, proprietário e instante de remoção da parede criada durante a rodada.
- `Partida` reúne todo o estado mutável da rodada: mapa, jogadores, vetores dinâmicos, tempo, pausa, encerramento e teclas.
- `RegistroHistorico` representa uma linha do `historico.csv`.

## Memória dinâmica

A matriz do mapa é criada com `new` depois da leitura das dimensões e liberada por `liberarMapa`. Bombas e chamas são armazenadas em vetores dinâmicos que começam com capacidade 2 e dobram quando ficam cheios. Ao remover uma bomba ou chama, os elementos seguintes são deslocados e a memória do vetor é liberada ao final da partida.

A mesma função template `crescerVetor` é usada para os vetores de bombas e chamas. As funções template de leitura traduzem os formatos `C` e `N` para a representação interna `#`, `+` e `.`.

## Mapas e histórico

O programa descobre os mapas tentando abrir `mapa1.txt`, `mapa2.txt` e assim por diante até encontrar o primeiro arquivo inexistente. Cada mapa é validado antes de ser exibido como disponível.

O histórico é gravado em CSV no formato:

```text
nome1,nome2,mapa,vitorias1,vitorias2,segundos
```

A opção **Histórico** lê o arquivo para um vetor alocado com a quantidade de registros válidos e exibe as 10 partidas mais recentes. Os nomes são validados para conter de 1 a 10 caracteres, sem espaços e sem vírgulas.
