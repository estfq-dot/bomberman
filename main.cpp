// Bomberman - T3: Menu principal
// Este arquivo concentra somente o menu e encaminha as acoes para jogo.cpp.
// A logica de mapas, jogadores, bombas, rodadas e historico fica em jogo.cpp.

#include <iostream>
using namespace std;

// Funcoes publicas implementadas em jogo.cpp e usadas pelo menu.
void ocultarCursor();
void mostrarCursor();
void jogar();
void mostrarHistorico();
void mostrarComoJogar();
void mostrarSobre();
void limparEntrada();

// Funcao principal: controla o menu Jogar, Historico, Como Jogar, Sobre e Fim.
int main(){
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);SetConsoleCP(CP_UTF8);
#endif
    ocultarCursor();
    int op=0;do{cout<<"\n================ BOMBERMAN T3 ================\n1. Jogar\n2. Historico\n3. Como jogar\n4. Sobre\n5. Fim\nOpcao: ";if(!(cin>>op)){limparEntrada();op=0;}switch(op){case 1:jogar();break;case 2:mostrarHistorico();break;case 3:mostrarComoJogar();break;case 4:mostrarSobre();break;case 5:cout<<"Encerrando.\n";break;default:cout<<"Opcao invalida.\n";}}while(op!=5);mostrarCursor();return 0;}
