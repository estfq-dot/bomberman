// Bomberman - T3: Duelo em tempo real
// Implementacao da logica do jogo, sem classes, vector ou variaveis globais de estado.
// Bibliotecas utilizadas: entrada/saida, arquivos, strings, tempo, teclado e recursos do sistema.
// A parte especifica do teclado e do console e selecionada pelo bloco _WIN32.
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <chrono>
#include <thread>
#include <cstdlib>
#include <ctime>
#include <new>
#include <cctype>
#include <cstdio>
#include <limits>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <conio.h>
#else
#include <unistd.h>
#include <termios.h>
#include <fcntl.h>
#endif
using namespace std;

// Configuracoes gerais e tempos de execucao do jogo.
// O ciclo dura aproximadamente 33 ms; cada jogador pode andar a cada 150 ms;
// o pavio dura 3 segundos e a chama permanece por 500 ms.
const int CICLO_JOGO_MS=33, INTERVALO_MOVIMENTO_MS=150, PAVIO_BOMBA_MS=3000;
// A rodada dura no maximo 120 segundos. Cada jogador pode manter 3 bombas,
// o alcance inicial e 2 celulas, ha ate 3 rodadas e sao necessarias 2 vitorias.
const int DURACAO_CHAMA_MS=500, DURACAO_RODADA_MS=120000, DURACAO_PAREDE_MS=5000;
const int MAX_BOMBAS_JOGADOR=3, MAX_PAREDES_JOGADOR=3, ALCANCE_BOMBA=2, MAX_RODADAS=3, VITORIAS_PARA_GANHAR=2;
using Relogio=chrono::steady_clock;
using Instante=Relogio::time_point;

// Tipos de celula e formatos aceitos nos arquivos de mapas.
enum TipoCelula { PAREDE, BLOCO, VAZIO };
enum FormatoMapa { FORMATO_C, FORMATO_N };
// Estruturas que representam os dados do jogo.
// Jogador guarda posicao, vida, pontuacao de rodadas e controle de movimento.
struct Jogador { string nome; int linha=0,coluna=0; bool vivo=true; int rodadasVencidas=0,bombasAtivas=0,paredesAtivas=0; int direcaoLinha=0,direcaoColuna=1; long long proximoPassoMs=0; };
// Mapa guarda dimensoes, titulo, formato, matriz atual e copia original.
// Os formatos C e N sao convertidos para a mesma representacao interna.
struct Mapa {
    int linhas=0,colunas=0; string titulo; FormatoMapa formato=FORMATO_C;
    char** celulas=nullptr; char** original=nullptr;
    int jogador1LinhaInicial=-1,jogador1ColunaInicial=-1,jogador2LinhaInicial=-1,jogador2ColunaInicial=-1;
};
// Bomba guarda posicao, proprietario, alcance e instante em que foi colocada.
struct Bomba { int linha=0,coluna=0,proprietario=0,alcance=ALCANCE_BOMBA; long long colocadaEmMs=0; bool jaExplodiu=false; };
// Chama representa uma celula perigosa e o instante em que ela desaparece.
struct Chama { int linha=0,coluna=0; long long apagaEmMs=0; };
// ParedeTemporaria representa uma barreira criada durante a rodada.
struct ParedeTemporaria { int linha=0,coluna=0,proprietario=0; long long removeEmMs=0; };
// RegistroHistorico corresponde a uma linha do arquivo historico.csv.
struct RegistroHistorico { string nomeJogador1,nomeJogador2; int numeroMapa=0,vitoriasJogador1=0,vitoriasJogador2=0,duracaoSegundos=0; };
// EstadoTeclas evita repetir a mesma acao enquanto a tecla continua pressionada.
struct EstadoTeclas {
    bool anterior[10]={false,false,false,false,false,false,false,false,false,false};
    bool pausaAnterior=false;
    bool escAnterior=false;
    bool aguardandoSoltura=true;
    bool parede1Anterior=false,parede2Anterior=false;
};
// Partida reune todo o estado mutavel de uma rodada e permite pausar/reiniciar.
struct Partida {
    Mapa mapa; Jogador jogadores[2]; Bomba* bombas=nullptr; int quantidadeBombas=0,capacidadeBombas=0;
    Chama* chamas=nullptr; int quantidadeChamas=0,capacidadeChamas=0; ParedeTemporaria* paredes=nullptr; int quantidadeParedes=0,capacidadeParedes=0; int numeroRodada=1;
    bool pausada=false,encerrada=false,abandonada=false; long long tempoJogoMs=0,ultimoInstanteRealMs=0;
    EstadoTeclas teclas;
};

// Retorna o tempo monotono em milissegundos para controlar o jogo em tempo real.
long long agoraMs(){ return chrono::duration_cast<chrono::milliseconds>(Relogio::now().time_since_epoch()).count(); }
void esperarCiclo(long long inicio){ long long falta=CICLO_JOGO_MS-(agoraMs()-inicio); if(falta>0) this_thread::sleep_for(chrono::milliseconds(falta)); }
void limparEntrada(){ cin.clear(); cin.ignore(numeric_limits<streamsize>::max(),'\n'); }
bool nomeValido(const string& nome){
    if(nome.empty()||nome.size()>10)return false;
    for(unsigned char ch:nome)if(ch==','||isspace(ch))return false;
    return true;
}
void pausarTela(){
    cout << "\nPressione ENTER para continuar.";
    cin.ignore(numeric_limits<streamsize>::max(), '\n');
    cin.get();
}

// Funcoes de memoria do mapa: inicializacao, copia e liberacao das matrizes.
void inicializarMapa(Mapa& m){ m=Mapa(); }
void liberarMatriz(char**& a,int linhas){ if(a){for(int i=0;i<linhas;i++) delete[] a[i]; delete[] a;} a=nullptr; }
void liberarMapa(Mapa& m){ liberarMatriz(m.celulas,m.linhas); liberarMatriz(m.original,m.linhas); inicializarMapa(m); }
void copiarMatriz(char** origem,char** destino,int l,int c){ for(int i=0;i<l;i++)for(int j=0;j<c;j++) destino[i][j]=origem[i][j]; }

template<typename T> bool armazenarCelula(T valor,Mapa& m,int l,int c,int& n1,int& n2,string& erro){
    int x=static_cast<int>(valor); char cel='.';
    if(static_cast<char>(x)=='#' && sizeof(T)==sizeof(char)) cel='#';
    else if(static_cast<char>(x)=='+' && sizeof(T)==sizeof(char)) cel='+';
    else if(static_cast<char>(x)=='.' && sizeof(T)==sizeof(char)) cel='.';
    else if(sizeof(T)==sizeof(char) && static_cast<char>(x)=='1'){n1++;m.jogador1LinhaInicial=l;m.jogador1ColunaInicial=c;}
    else if(sizeof(T)==sizeof(char) && static_cast<char>(x)=='2'){n2++;m.jogador2LinhaInicial=l;m.jogador2ColunaInicial=c;}
    else if(sizeof(T)!=sizeof(char) && x==1) cel='#';
    else if(sizeof(T)!=sizeof(char) && x==2) cel='+';
    else if(sizeof(T)!=sizeof(char) && x==0) cel='.';
    else if(sizeof(T)!=sizeof(char) && x==3){n1++;m.jogador1LinhaInicial=l;m.jogador1ColunaInicial=c;}
    else if(sizeof(T)!=sizeof(char) && x==4){n2++;m.jogador2LinhaInicial=l;m.jogador2ColunaInicial=c;}
    else { erro="valor invalido para o formato informado"; return false; }
    m.celulas[l][c]=cel; return true;
}
template<typename T> bool lerLinhaCelulas(ifstream& arq,Mapa& m,int l,int& n1,int& n2,string& erro){
    string linha; if(!getline(arq,linha)){erro="menos linhas de arena do que o informado";return false;}
    if(!linha.empty()&&linha.back()=='\r') linha.pop_back();
    if(sizeof(T)==sizeof(char)){
        if((int)linha.size()!=m.colunas){erro="quantidade de caracteres diferente das colunas";return false;}
        for(int c=0;c<m.colunas;c++) if(!armazenarCelula((char)linha[c],m,l,c,n1,n2,erro)) return false;
    } else {
        istringstream ss(linha); for(int c=0;c<m.colunas;c++){int v;if(!(ss>>v)){erro="menos valores na linha";return false;}if(!armazenarCelula(v,m,l,c,n1,n2,erro))return false;}
        string extra;if(ss>>extra){erro="mais valores na linha";return false;}
    } return true;
}
// Le e valida um mapa: dimensoes, formato, titulo, celulas e jogadores.
// Em caso de erro, retorna a justificativa sem encerrar o programa.
bool carregarMapa(const string& nome,Mapa& m,string& erro){
    liberarMapa(m); ifstream arq(nome); if(!arq){erro="arquivo nao encontrado";return false;}
    int l,c;char f; if(!(arq>>l>>c>>f)){erro="primeira linha ausente ou invalida";return false;}
    if(l<5||c<5){erro="dimensoes menores que 5 x 5";return false;} if(f!='C'&&f!='N'){erro="formato deve ser C ou N";return false;}
    string resto;getline(arq,resto);string extra;if(istringstream(resto)>>extra){erro="dados extras na primeira linha";return false;}
    m.linhas=l;m.colunas=c;m.formato=(f=='C'?FORMATO_C:FORMATO_N); if(!getline(arq,m.titulo)||m.titulo.empty()){erro="titulo ausente";liberarMapa(m);return false;} if(!m.titulo.empty()&&m.titulo.back()=='\r')m.titulo.pop_back();
    try{m.celulas=new char*[l];m.original=new char*[l];for(int i=0;i<l;i++){m.celulas[i]=new char[c];m.original[i]=new char[c];}}catch(const bad_alloc&){erro="memoria insuficiente";liberarMapa(m);return false;}
    int n1=0,n2=0;for(int i=0;i<l;i++){bool ok=(f=='C'?lerLinhaCelulas<char>(arq,m,i,n1,n2,erro):lerLinhaCelulas<int>(arq,m,i,n1,n2,erro));if(!ok){liberarMapa(m);return false;}}
    if(n1!=1||n2!=1){erro="o mapa deve ter exatamente um jogador 1 e um jogador 2";liberarMapa(m);return false;} string linha;if(getline(arq,linha)){erro="conteudo extra apos a arena";liberarMapa(m);return false;}
    copiarMatriz(m.celulas,m.original,l,c); return true;
}
// Descobre os mapas existentes em sequencia: mapa1.txt, mapa2.txt e assim por diante.
int descobrirQuantidadeMapas(){int q=0;while(true){ifstream a("mapa"+to_string(q+1)+".txt");if(!a)break;q++;}return q;}

// Vetores dinamicos de bombas e chamas comecam pequenos e dobram de capacidade.
// A funcao template crescerVetor e usada para os dois tipos.
void crescerVetorTemplate(Bomba*& v,int& qtd,int& cap); void crescerVetorTemplate(Chama*& v,int& qtd,int& cap);
template<typename T> void removerVetor(T*& v,int& qtd,int indice){if(indice<0||indice>=qtd)return;for(int i=indice;i<qtd-1;i++)v[i]=v[i+1];qtd--;}
template<typename T> bool crescerVetor(T*& v,int& qtd,int& cap){int nova=(cap==0?2:cap*2);try{T* n=new T[nova];for(int i=0;i<qtd;i++)n[i]=v[i];delete[] v;v=n;cap=nova;return true;}catch(const bad_alloc&){return false;}}
void liberarElementos(Partida& p){delete[] p.bombas;delete[] p.chamas;delete[] p.paredes;p.bombas=nullptr;p.chamas=nullptr;p.paredes=nullptr;p.quantidadeBombas=p.quantidadeChamas=p.quantidadeParedes=p.capacidadeBombas=p.capacidadeChamas=p.capacidadeParedes=0;}

// Consultas de ocupacao: verificam bombas, chamas, limites e jogadores.
// A colisao com chama elimina o jogador que estiver exatamente naquela celula.
bool temBomba(const Partida& p,int l,int c){for(int i=0;i<p.quantidadeBombas;i++)if(!p.bombas[i].jaExplodiu&&p.bombas[i].linha==l&&p.bombas[i].coluna==c)return true;return false;}
bool temChama(const Partida& p,int l,int c){for(int i=0;i<p.quantidadeChamas;i++)if(p.chamas[i].linha==l&&p.chamas[i].coluna==c)return true;return false;}
bool temParede(const Partida& p,int l,int c){for(int i=0;i<p.quantidadeParedes;i++)if(p.paredes[i].linha==l&&p.paredes[i].coluna==c)return true;return false;}
bool dentro(const Mapa& m,int l,int c){return l>=0&&l<m.linhas&&c>=0&&c<m.colunas;}
bool ocupadoPorJogador(const Partida& p,int l,int c,int ignorar){for(int i=0;i<2;i++)if(i!=ignorar&&p.jogadores[i].vivo&&p.jogadores[i].linha==l&&p.jogadores[i].coluna==c)return true;return false;}
void matarEmChamas(Partida& p){for(int i=0;i<2;i++)if(p.jogadores[i].vivo&&temChama(p,p.jogadores[i].linha,p.jogadores[i].coluna))p.jogadores[i].vivo=false;}
void adicionarChama(Partida& p,int l,int c,long long agora){if(temChama(p,l,c))return;if(p.quantidadeChamas==p.capacidadeChamas&&!crescerVetor(p.chamas,p.quantidadeChamas,p.capacidadeChamas))return;p.chamas[p.quantidadeChamas++]={l,c,agora+DURACAO_CHAMA_MS};}
// Explode uma bomba em cruz, respeitando paredes e destruindo o primeiro bloco.
// Ao atingir outra bomba, inicia imediatamente uma explosao em cadeia.
void explodirBomba(Partida& p,int indice,long long agora){
    if(indice<0||indice>=p.quantidadeBombas||p.bombas[indice].jaExplodiu)return;
    // Copia os dados antes da recursao da cadeia de explosoes.
    int l=p.bombas[indice].linha,c=p.bombas[indice].coluna,alcance=p.bombas[indice].alcance;
    p.bombas[indice].jaExplodiu=true;adicionarChama(p,l,c,agora);
    const int dl[4]={-1,1,0,0},dc[4]={0,0,-1,1};
    for(int d=0;d<4;d++)for(int passo=1;passo<=alcance;passo++){int nl=l+dl[d]*passo,nc=c+dc[d]*passo;if(!dentro(p.mapa,nl,nc))break;if(p.mapa.celulas[nl][nc]=='#'||temParede(p,nl,nc))break;adicionarChama(p,nl,nc,agora);if(p.mapa.celulas[nl][nc]=='+'){p.mapa.celulas[nl][nc]='.';break;}for(int k=0;k<p.quantidadeBombas;k++)if(!p.bombas[k].jaExplodiu&&p.bombas[k].linha==nl&&p.bombas[k].coluna==nc)explodirBomba(p,k,agora);}
    matarEmChamas(p);
}
// Atualiza pavios, explosoes, remocao de bombas e expiracao das chamas.
void atualizarBombas(Partida& p,long long agora){for(int i=0;i<p.quantidadeBombas;i++)if(!p.bombas[i].jaExplodiu&&agora-p.bombas[i].colocadaEmMs>=PAVIO_BOMBA_MS)explodirBomba(p,i,agora);for(int i=p.quantidadeBombas-1;i>=0;i--)if(p.bombas[i].jaExplodiu){p.jogadores[p.bombas[i].proprietario].bombasAtivas--;removerVetor(p.bombas,p.quantidadeBombas,i);}for(int i=p.quantidadeChamas-1;i>=0;i--)if(agora>=p.chamas[i].apagaEmMs)removerVetor(p.chamas,p.quantidadeChamas,i);for(int i=p.quantidadeParedes-1;i>=0;i--)if(agora>=p.paredes[i].removeEmMs){p.jogadores[p.paredes[i].proprietario].paredesAtivas--;removerVetor(p.paredes,p.quantidadeParedes,i);}matarEmChamas(p);}
// Coloca uma bomba na celula do jogador, respeitando o limite de tres ativas.
void colocarBomba(Partida& p,int jogador){if(!p.jogadores[jogador].vivo||p.jogadores[jogador].bombasAtivas>=MAX_BOMBAS_JOGADOR||temBomba(p,p.jogadores[jogador].linha,p.jogadores[jogador].coluna))return;if(p.quantidadeBombas==p.capacidadeBombas&&!crescerVetor(p.bombas,p.quantidadeBombas,p.capacidadeBombas))return;p.bombas[p.quantidadeBombas++]={p.jogadores[jogador].linha,p.jogadores[jogador].coluna,jogador,ALCANCE_BOMBA,p.tempoJogoMs,false};p.jogadores[jogador].bombasAtivas++;}
// Coloca uma parede na celula imediatamente a frente, se estiver livre.
void colocarParede(Partida& p,int jogador){Jogador& x=p.jogadores[jogador];if(!x.vivo||x.paredesAtivas>=MAX_PAREDES_JOGADOR)return;int l=x.linha+x.direcaoLinha,c=x.coluna+x.direcaoColuna;if(!dentro(p.mapa,l,c)||p.mapa.celulas[l][c]!='.'||temBomba(p,l,c)||temChama(p,l,c)||temParede(p,l,c)||ocupadoPorJogador(p,l,c,jogador))return;if(p.quantidadeParedes==p.capacidadeParedes&&!crescerVetor(p.paredes,p.quantidadeParedes,p.capacidadeParedes))return;p.paredes[p.quantidadeParedes++]={l,c,jogador,p.tempoJogoMs+DURACAO_PAREDE_MS};x.paredesAtivas++;}
// Move um jogador uma celula por vez e aplica paredes, blocos, bombas e adversario.
void moverJogador(Partida& p,int j,int dl,int dc){Jogador& x=p.jogadores[j];if(!x.vivo)return;x.direcaoLinha=dl;x.direcaoColuna=dc;if(p.tempoJogoMs<x.proximoPassoMs)return;int nl=x.linha+dl,nc=x.coluna+dc;if(!dentro(p.mapa,nl,nc)||p.mapa.celulas[nl][nc]!='.'||temBomba(p,nl,nc)||temParede(p,nl,nc)||ocupadoPorJogador(p,nl,nc,j))return;x.linha=nl;x.coluna=nc;x.proximoPassoMs=p.tempoJogoMs+INTERVALO_MOVIMENTO_MS;matarEmChamas(p);}
void atualizarRelogio(Partida* p,long long agora,long long& ultimo){if(!p->pausada){long long delta=agora-ultimo;if(delta>0)p->tempoJogoMs+=delta;}ultimo=agora;}

#ifdef _WIN32
// Le simultaneamente o estado das teclas no Windows.
bool tecla(int k){
    SHORT estado=GetAsyncKeyState(k);
    return (estado&0x8000)!=0;
}
bool teclaShift(){
    return tecla(VK_LSHIFT)||tecla(VK_RSHIFT);
}
bool confirmarAbandono(){
    return MessageBoxA(nullptr,"Deseja abandonar a partida?","Bomberman",MB_YESNO|MB_ICONQUESTION)==IDYES;
}
void limparTeclasDeMovimento(EstadoTeclas& teclas){
    for(int i=0;i<10;i++)
        teclas.anterior[i]=false;
    teclas.aguardandoSoltura=true;
    teclas.parede1Anterior=false;
    teclas.parede2Anterior=false;
}
// O quadro e sempre desenhado a partir do topo da JANELA visivel.
void posicionarInicio(){HANDLE h=GetStdHandle(STD_OUTPUT_HANDLE);CONSOLE_SCREEN_BUFFER_INFO info;COORD c={0,0};if(GetConsoleScreenBufferInfo(h,&info)){c.Y=info.srWindow.Top;if(!SetConsoleCursorPosition(h,c))cout<<"\033[H";}else cout<<"\033[H";}
void limparTela(){HANDLE h=GetStdHandle(STD_OUTPUT_HANDLE);CONSOLE_SCREEN_BUFFER_INFO info;DWORD n;COORD o={0,0};if(GetConsoleScreenBufferInfo(h,&info)){DWORD t=(DWORD)info.dwSize.X*(DWORD)info.dwSize.Y;FillConsoleOutputCharacterA(h,' ',t,o,&n);FillConsoleOutputAttribute(h,info.wAttributes,t,o,&n);COORD c={0,info.srWindow.Top};SetConsoleCursorPosition(h,c);}else cout<<"\033[2J\033[H"<<flush;}
void ocultarCursor(){HANDLE h=GetStdHandle(STD_OUTPUT_HANDLE);CONSOLE_CURSOR_INFO info;if(GetConsoleCursorInfo(h,&info)){info.bVisible=FALSE;SetConsoleCursorInfo(h,&info);}cout<<"\033[?25l"<<flush;}
void mostrarCursor(){HANDLE h=GetStdHandle(STD_OUTPUT_HANDLE);CONSOLE_CURSOR_INFO info;if(GetConsoleCursorInfo(h,&info)){info.bVisible=TRUE;SetConsoleCursorInfo(h,&info);}cout<<"\033[?25h"<<flush;}
void descartarEntradaPendente(){FlushConsoleInputBuffer(GetStdHandle(STD_INPUT_HANDLE));}
void esperarSoltarEnter(){FlushConsoleInputBuffer(GetStdHandle(STD_INPUT_HANDLE));for(int i=0;i<100&&tecla(VK_RETURN);i++)this_thread::sleep_for(chrono::milliseconds(10));}
#else
void posicionarInicio(){cout<<"\033[H";}
void limparTela(){cout<<"\033[2J\033[H"<<flush;}
void ocultarCursor(){}
void mostrarCursor(){}
void descartarEntradaPendente(){}
void esperarSoltarEnter(){}
#endif
// Interface visual: monta o quadro inteiro em memoria e o redesenha sem limpar com system().
// Exibe mapa, jogadores, bombas, chamas, rodada, pontuacao e tempo restante.
void desenhar(const Partida& p){ostringstream o; // quadro montado em memoria e escrito de uma vez (evita piscar)
    o<<"BOMBERMAN - Rodada "<<p.numeroRodada<<" | "<<p.jogadores[0].nome<<" "<<p.jogadores[0].rodadasVencidas<<" x "<<p.jogadores[1].rodadasVencidas<<" "<<p.jogadores[1].nome<<"\n";long long restante=(DURACAO_RODADA_MS-p.tempoJogoMs)/1000;if(restante<0)restante=0;o<<"Mapa: "<<p.mapa.titulo<<" | Tempo: "<<(restante/60)<<":"<<(restante%60<10?"0":"")<<(restante%60)<<" | "<<(p.pausada?"PAUSADO":"       ")<<"\n";o<<"Bombas disponiveis: "<<MAX_BOMBAS_JOGADOR-p.jogadores[0].bombasAtivas<<" / "<<MAX_BOMBAS_JOGADOR-p.jogadores[1].bombasAtivas<<"\n";
    for(int i=0;i<p.mapa.linhas;i++){for(int j=0;j<p.mapa.colunas;j++){char s=p.mapa.celulas[i][j];if(p.jogadores[0].vivo&&p.jogadores[0].linha==i&&p.jogadores[0].coluna==j)s='1';else if(p.jogadores[1].vivo&&p.jogadores[1].linha==i&&p.jogadores[1].coluna==j)s='2';else if(temBomba(p,i,j))s='B';else if(temChama(p,i,j))s='*';else if(temParede(p,i,j))s='|';o<<s<<s;}o<<"\n";}o<<"J1: WASD move, F bomba, G parede | J2: setas, ENTER bomba, SHIFT parede | P pausa | ESC abandona\n";posicionarInicio();cout<<o.str()<<flush;}
// Converte teclado em acoes dos dois jogadores, pausa e abandono confirmado.
void lerAcoes(Partida& p){
#ifdef _WIN32
    bool atual[10]={
        tecla('W'),tecla('S'),tecla('A'),tecla('D'),tecla('F'),
        tecla(VK_UP),tecla(VK_DOWN),tecla(VK_LEFT),
        tecla(VK_RIGHT),tecla(VK_RETURN)
    };
    bool pAtual=tecla('P'),escAtual=tecla(VK_ESCAPE),parede1Atual=tecla('G'),parede2Atual=teclaShift();
    bool alguma=false;

    for(int i=0;i<10;i++)
        if(atual[i]) alguma=true;
    alguma=alguma||parede1Atual||parede2Atual;

    if(pAtual&&!p.teclas.pausaAnterior){
        p.pausada=!p.pausada;
        if(p.pausada)
            limparTeclasDeMovimento(p.teclas);
    }
    p.teclas.pausaAnterior=pAtual;

    if(escAtual&&!p.teclas.escAnterior&&confirmarAbandono())
        p.abandonada=true;
    p.teclas.escAnterior=escAtual;

    if(p.teclas.aguardandoSoltura){
        if(!alguma)
            p.teclas.aguardandoSoltura=false;
        for(int i=0;i<10;i++)
            p.teclas.anterior[i]=atual[i];
        return;
    }

    if(p.pausada){
        for(int i=0;i<10;i++)
            p.teclas.anterior[i]=atual[i];
        p.teclas.parede1Anterior=parede1Atual;
        p.teclas.parede2Anterior=parede2Atual;
        return;
    }

    if(atual[0]&&(!p.teclas.anterior[0]||p.tempoJogoMs>=p.jogadores[0].proximoPassoMs)) moverJogador(p,0,-1,0);
    else if(atual[1]&&(!p.teclas.anterior[1]||p.tempoJogoMs>=p.jogadores[0].proximoPassoMs)) moverJogador(p,0,1,0);
    else if(atual[2]&&(!p.teclas.anterior[2]||p.tempoJogoMs>=p.jogadores[0].proximoPassoMs)) moverJogador(p,0,0,-1);
    else if(atual[3]&&(!p.teclas.anterior[3]||p.tempoJogoMs>=p.jogadores[0].proximoPassoMs)) moverJogador(p,0,0,1);
    if(atual[4]&&!p.teclas.anterior[4]) colocarBomba(p,0);
    if(parede1Atual&&!p.teclas.parede1Anterior) colocarParede(p,0);

    if(atual[5]&&(!p.teclas.anterior[5]||p.tempoJogoMs>=p.jogadores[1].proximoPassoMs)) moverJogador(p,1,-1,0);
    else if(atual[6]&&(!p.teclas.anterior[6]||p.tempoJogoMs>=p.jogadores[1].proximoPassoMs)) moverJogador(p,1,1,0);
    else if(atual[7]&&(!p.teclas.anterior[7]||p.tempoJogoMs>=p.jogadores[1].proximoPassoMs)) moverJogador(p,1,0,-1);
    else if(atual[8]&&(!p.teclas.anterior[8]||p.tempoJogoMs>=p.jogadores[1].proximoPassoMs)) moverJogador(p,1,0,1);
    if(atual[9]&&!p.teclas.anterior[9]) colocarBomba(p,1);
    if(parede2Atual&&!p.teclas.parede2Anterior) colocarParede(p,1);

    for(int i=0;i<10;i++)
        p.teclas.anterior[i]=atual[i];
    p.teclas.parede1Anterior=parede1Atual;
    p.teclas.parede2Anterior=parede2Atual;
#else
    (void)p;
#endif
}
// Restaura o mapa original, limpa bombas/chamas e reinicia as posicoes da rodada.
void iniciarRodada(Partida& p){copiarMatriz(p.mapa.original,p.mapa.celulas,p.mapa.linhas,p.mapa.colunas);liberarElementos(p);p.jogadores[0].linha=p.mapa.jogador1LinhaInicial;p.jogadores[0].coluna=p.mapa.jogador1ColunaInicial;p.jogadores[1].linha=p.mapa.jogador2LinhaInicial;p.jogadores[1].coluna=p.mapa.jogador2ColunaInicial;for(int i=0;i<2;i++){p.jogadores[i].vivo=true;p.jogadores[i].bombasAtivas=0;p.jogadores[i].paredesAtivas=0;p.jogadores[i].direcaoLinha=0;p.jogadores[i].direcaoColuna=(i==0?1:-1);p.jogadores[i].proximoPassoMs=0;}p.tempoJogoMs=0;p.pausada=false;p.abandonada=false;p.encerrada=false;p.teclas=EstadoTeclas();}
// Executa o ciclo em tempo real ate haver vencedor, empate, limite de tempo ou abandono.
int jogarRodada(Partida& p){iniciarRodada(p);long long ultimo=agoraMs();while(!p.encerrada&&!p.abandonada){long long inicio=agoraMs();atualizarRelogio(&p,inicio,ultimo);if(!p.pausada)atualizarBombas(p,p.tempoJogoMs);lerAcoes(p);desenhar(p);if((!p.jogadores[0].vivo&&!p.jogadores[1].vivo)||p.tempoJogoMs>=DURACAO_RODADA_MS){p.encerrada=true;break;}if(!p.jogadores[0].vivo||!p.jogadores[1].vivo){p.encerrada=true;break;}esperarCiclo(inicio);}if(p.abandonada)return -1;if(p.jogadores[0].vivo&&!p.jogadores[1].vivo)return 0;if(p.jogadores[1].vivo&&!p.jogadores[0].vivo)return 1;return 2;}

// Historico: acrescenta uma linha CSV com nomes, mapa, vitorias e segundos jogados.
bool gravarHistorico(const RegistroHistorico& r){ofstream a("historico.csv",ios::app);if(!a)return false;a<<r.nomeJogador1<<','<<r.nomeJogador2<<','<<r.numeroMapa<<','<<r.vitoriasJogador1<<','<<r.vitoriasJogador2<<','<<r.duracaoSegundos<<'\n';return (bool)a;}
// Le o historico.csv para um vetor dinamico de registros.
int carregarHistorico(RegistroHistorico*& v){v=nullptr;ifstream a("historico.csv");if(!a)return 0;string linha;int n=0;while(getline(a,linha))if(!linha.empty())n++;if(n==0)return 0;try{v=new RegistroHistorico[n];}catch(const bad_alloc&){return 0;}a.clear();a.seekg(0);int i=0;while(getline(a,linha)){if(linha.empty())continue;istringstream ss(linha);string x[6];int q=0;while(q<6&&getline(ss,x[q],','))q++;if(q==6){v[i].nomeJogador1=x[0];v[i].nomeJogador2=x[1];try{v[i].numeroMapa=stoi(x[2]);v[i].vitoriasJogador1=stoi(x[3]);v[i].vitoriasJogador2=stoi(x[4]);v[i].duracaoSegundos=stoi(x[5]);i++;}catch(...){}}}return i;}
// Menu Historico: exibe o total e as dez partidas mais recentes.
void mostrarHistorico(){RegistroHistorico* v=nullptr;int n=carregarHistorico(v);cout<<"\nHISTORICO - total de partidas: "<<n<<"\n";int inicio=n>10?n-10:0;for(int i=inicio;i<n;i++)cout<<v[i].nomeJogador1<<" x "<<v[i].nomeJogador2<<" | mapa "<<v[i].numeroMapa<<" | "<<v[i].vitoriasJogador1<<" x "<<v[i].vitoriasJogador2<<" | "<<v[i].duracaoSegundos<<" s\n";delete[] v;pausarTela();}
// Menus informativos: regras/controles e informacoes da equipe.
void mostrarComoJogar(){cout<<"\nCOMO JOGAR\nJogador 1: W,A,S,D move; F coloca bomba; G coloca parede temporaria.\nJogador 2: setas movem; ENTER coloca bomba; SHIFT coloca parede temporaria.\nP pausa/continua; ESC abandona.\nBombas explodem em 3 s, chamas duram 0,5 s e alcancam 2 celulas.\nCada jogador pode manter 3 bombas e ate 3 paredes temporarias de 5 segundos. A partida tem ate 3 rodadas; vence quem ganhar 2.\n";pausarTela();}
void mostrarSobre(){cout<<"\nSOBRE\nBomberman - Duelo em tempo real\nAlgoritmos e Programacao II\nProfessor: Thiago Felski Pereira\nEquipe: Artur Ximendes, Bruno Delfino e Pedro de Moraes\nDezembro/2026\n";pausarTela();}
// Menu Jogar: lista mapas validos e informa o motivo dos mapas recusados.
void listarMapas(){int q=descobrirQuantidadeMapas();if(!q){cout<<"Nenhum mapa encontrado.\n";return;}for(int i=1;i<=q;i++){Mapa m;string e;if(carregarMapa("mapa"+to_string(i)+".txt",m,e))cout<<i<<" - "<<m.titulo<<" ("<<m.linhas<<"x"<<m.colunas<<")\n";else cout<<i<<" - indisponivel: "<<e<<"\n";liberarMapa(m);}}
// Fluxo completo de uma partida: escolhe mapa, le nomes, executa rodadas e grava o historico.
void jogar(){int q=descobrirQuantidadeMapas();if(!q){cout<<"Nenhum mapa encontrado.\n";pausarTela();return;}listarMapas();cout<<"0 - mapa aleatorio\nEscolha: ";int escolha;if(!(cin>>escolha)){limparEntrada();return;}int mapaEscolhido=escolha;if(escolha==0){srand((unsigned)chrono::high_resolution_clock::now().time_since_epoch().count());for(int tent=0;tent<q*2;tent++){int x=rand()%q+1;Mapa t;string e;if(carregarMapa("mapa"+to_string(x)+".txt",t,e)){mapaEscolhido=x;liberarMapa(t);break;}liberarMapa(t);}}if(mapaEscolhido<1||mapaEscolhido>q){cout<<"Mapa invalido.\n";pausarTela();return;}Partida p;string e;if(!carregarMapa("mapa"+to_string(mapaEscolhido)+".txt",p.mapa,e)){cout<<"Mapa indisponivel: "<<e<<"\n";pausarTela();return;}limparEntrada();for(int i=0;i<2;i++){while(true){cout<<"Nome do jogador "<<i+1<<" (ate 10 caracteres, sem espacos ou virgulas): "<<flush;getline(cin,p.jogadores[i].nome);if(nomeValido(p.jogadores[i].nome))break;cout<<"Nome invalido. Use de 1 a 10 caracteres, sem espacos e sem virgulas.\n";}}limparTela();esperarSoltarEnter();long long duracaoEfetivaMs=0;while(p.numeroRodada<=MAX_RODADAS&&p.jogadores[0].rodadasVencidas<VITORIAS_PARA_GANHAR&&p.jogadores[1].rodadasVencidas<VITORIAS_PARA_GANHAR){int vencedor=jogarRodada(p);duracaoEfetivaMs+=p.tempoJogoMs;if(vencedor<0)break;if(vencedor<2)p.jogadores[vencedor].rodadasVencidas++;p.numeroRodada++;}descartarEntradaPendente();RegistroHistorico r{p.jogadores[0].nome,p.jogadores[1].nome,mapaEscolhido,p.jogadores[0].rodadasVencidas,p.jogadores[1].rodadasVencidas,(int)(duracaoEfetivaMs/1000)};gravarHistorico(r);cout<<"\nPartida encerrada: "<<r.vitoriasJogador1<<" x "<<r.vitoriasJogador2<<"\n";pausarTela();liberarElementos(p);liberarMapa(p.mapa);}
// Funcao principal: controla o menu Jogar, Historico, Como Jogar, Sobre e Fim.
