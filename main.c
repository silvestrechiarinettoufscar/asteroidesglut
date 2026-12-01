/*
 Silvestre Chiari Netto - 854856
 Rafael Marcondes Basso - 847097
*/
#include <stdio.h>
#include <GL/glut.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#define LARGURA 800
#define ALTURA 600
#define PI 3.14159265358979
#define RAD(g) ((g) * PI / 180.0)
//estados do jogo
#define JOGANDO 0
#define DERROTA 1
#define VITORIA 2
//jogo atualiza a 16 ms (~60 vezes por segundo)
#define FRAME_MS 16
//constantes dos asteroides
#define QTD_ASTEROIDES 8
#define N_VERTICES 10
#define AREA_MINIMA 3000.0
#define VEL_ASTEROIDE 1.5
#define VEL_DISPARO 9.0
#define TEMP_SPAWN 2000
//constantes da nave
#define GIRO_NAVE 4.0   //quanto ela gira enquanto aperta uma das setas
#define ACELERACAO 0.15
#define ATRITO 0.99
int pontos = 0;//pontuação
int estado = JOGANDO;//estado atual 0 jogando, 1 perdeu, 2 ganhou
//{ asteroide
typedef struct vertice {
    float x, y;
    struct vertice *prox;
} Vertice;

typedef struct asteroide {
    Vertice *forma;          //lista de vértices do asteroide
    float x, y;              //posição no espaço dele
    float direcao;           //direção dele em graus
    float area, raio;
    int tempoEntrada;        //quando ele aparece no jogo, em ms
    struct asteroide *prox;
} Asteroide;
typedef struct {
    Asteroide *inicio, *fim;
} FilaAsteroides;
FilaAsteroides filaEspera;     //asteroides que ainda vão entrar em jogo
Asteroide *emJogo = NULL;      //lista de asteroides visíveis
//}
//{ Nave e disparo
typedef struct disparo {
    float x, y, direcao;
    struct disparo *prox;
} Disparo;

typedef struct {
    Disparo *inicio, *fim;
    int tamanho;
} FilaDisparos;

typedef struct {
    float x, y, direcao;
    float vx, vy;
} Nave;

Nave nave;
FilaDisparos filaDisparos;
//}
int tempoJogo = 0;
int teclaEsq, teclaDir, teclaCima;

//numero real aleatorio de 0 a 1
float aleatorio()
{
    return (float)rand() / RAND_MAX;
}

//Faz o objeto reaparecer do outro lado da tela
void contorna(float *x, float *y, float margem)
{
    if (*x < -margem) {
        *x = LARGURA + margem;
    } else if (*x > LARGURA + margem) {
        *x = -margem;
    }
    if (*y < -margem) {
        *y = ALTURA + margem;
    } else if (*y > ALTURA + margem) {
        *y = -margem;
    }
}

//Lista de vértices
void insereVertice(Vertice **inicio, Vertice **fim, float x, float y)
{
    Vertice *v = (Vertice *) malloc(sizeof(Vertice));
    v->x = x;
    v->y = y;
    v->prox = NULL;
    if (*inicio == NULL) {
        *inicio = v;
    } else {
        (*fim)->prox = v;
    }
    *fim = v;
}

void liberaAsteroide(Asteroide *a)
{
    Vertice *v = a->forma, *aux;
    while (v != NULL) {
        aux = v->prox;
        free(v);
        v = aux;
    }
    free(a);
}

// Área do asteroide pela fórmula do cadarço
float calculaArea(Vertice *forma)
{
    Vertice *p, *q;
    float area = 0;

    for (p = forma; p != NULL; p = p->prox) {
        q = p->prox;
        if (q == NULL) {
            q = forma;
        }
        area += p->x * q->y - q->x * p->y;
    }
    return fabs(area) / 2;
}

//Fila de asteroides

void enfileiraAsteroide(FilaAsteroides *f, Asteroide *a)
{
    a->prox = NULL;
    if (f->fim == NULL) {
        f->inicio = a;
    } else {
        f->fim->prox = a;
    }
    f->fim = a;
}

Asteroide *desenfileiraAsteroide(FilaAsteroides *f)
{
    Asteroide *a = f->inicio;
    if (a == NULL) {
        return NULL;
    }
    f->inicio = a->prox;
    if (f->inicio == NULL) {
        f->fim = NULL;
    }
    a->prox = NULL;
    return a;
}

//{ Manipulações da lista de asteroides em jogo

void insereEmJogo(Asteroide *a)
{
    a->prox = emJogo;
    emJogo = a;
}

void removeEmJogo(Asteroide *a)
{
    Asteroide *ant = NULL, *p = emJogo;
    while (p != NULL && p != a) {
        ant = p;
        p = p->prox;
    }
    if (p == NULL) {
        return;
    }
    if (ant == NULL) {
        emJogo = p->prox;
    } else {
        ant->prox = p->prox;
    }
}

//Criação dos asteroides
Asteroide *criaAsteroide(int tempo)
{
    Asteroide *a = (Asteroide *) malloc(sizeof(Asteroide));
    Vertice *fim = NULL;
    int i;
    float ang, r, raio = 35 + aleatorio() * 10;

    a->forma = NULL;
    for (i = 0; i < N_VERTICES; i++) {
        ang = 2 * PI * i / N_VERTICES;
        r = raio * (0.75 + 0.4 * aleatorio());
        insereVertice(&a->forma, &fim, r * cos(ang), r * sin(ang));
    }

    //surge atras da borda esquerda ou inferior, indo em direção aleatória
    if (rand() % 2) {
        a->x = aleatorio() * LARGURA;
        a->y = -raio;
    } else {
        a->x = -raio;
        a->y = aleatorio() * ALTURA;
    }
    a->direcao = aleatorio() * 360;
    a->tempoEntrada = tempo;
    a->prox = NULL;
    a->area = calculaArea(a->forma);
    a->raio = raio * 1.15;
    return a;
}

//Divisão do asteroide

// Retorna a lista de vertices do asteroide cortado na  vertical
// lado = 1 fica com a parte da direita; lado = -1, com a da esquerda
Vertice *cortaPoligono(Vertice *forma, float corte, int lado)
{
    Vertice *ini = NULL, *fim = NULL, *p, *q;
    float distanciap, distanciaq, y;

    for (p = forma; p != NULL; p = p->prox) {
        q = p->prox;
        if (q == NULL) {
            q = forma;
        }
        //distâncias até o lado do corte
        distanciap = lado * (p->x - corte);
        distanciaq = lado * (q->x - corte);
        if (distanciap >= 0) {
            insereVertice(&ini, &fim, p->x, p->y);
        }
        if ((distanciap > 0 && distanciaq < 0) || (distanciap < 0 && distanciaq > 0)) {
            //a aresta p-q cruza a reta: insere o ponto de cruzamento
            y = p->y + (q->y - p->y) * (corte - p->x) / (q->x - p->x);
            insereVertice(&ini, &fim, corte, y);
        }
    }
    return ini;
}

// Cria uma das metades a da direita segue para a direita e a da esquerda para a esquerda
Asteroide *criaMetade(Asteroide *orig, float corte, int lado)
{
    Asteroide *a = (Asteroide *) malloc(sizeof(Asteroide));

    *a = *orig;
    a->prox = NULL;
    a->forma = cortaPoligono(orig->forma, corte, lado);
    a->area = calculaArea(a->forma);
    if (lado == 1) {
        a->direcao = 0;
    } else {
        a->direcao = 180;
    }
    return a;
}

void atingeAsteroide(Asteroide *a)
{
    Vertice *v;
    float soma = 0, corte;
    int n = 0;

    removeEmJogo(a);
    //adiciona pontos ao acertar
    pontos += a->area/2;
    if (a->area > AREA_MINIMA) {
        //adiciona pontos ao dividir
        pontos += a->area/2;
        //o corte passa pelo meio, média dos x dos vértices
        for (v = a->forma; v != NULL; v = v->prox) {
            soma += v->x;
            n++;
        }
        corte = soma / n;
        insereEmJogo(criaMetade(a, corte, 1));
        insereEmJogo(criaMetade(a, corte, -1));
    }
    liberaAsteroide(a);
}

// Testa se o ponto (px, py) está dentro do polígono do asteroide
int pontoDentro(Asteroide *a, float px, float py)
{
    Vertice *p, *q;
    float lx = px - a->x, ly = py - a->y;
    int dentro = 0;
    //percorre a lista de verticies do asteroide
    for (p = a->forma; p != NULL; p = p->prox) {
        q = p->prox;
        if (q == NULL) {
            q = a->forma;
        }
        //verifica se o ponto cruza entre dois vertices
        if ((p->y > ly) != (q->y > ly) && lx < (q->x - p->x) * (ly - p->y) / (q->y - p->y) + p->x) {
            dentro = !dentro;
        }
    }
    return dentro;
}
// Testa se a nave encostou em algum asteroide em jogo
int naveColidiu()
{
    Asteroide *a;
    float c = cos(RAD(nave.direcao)), s = sin(RAD(nave.direcao));
    //mesmos pontos usados para desenhar a nave bico, inferior esquerda, inferior direita e centro
    float px[4], py[4];
    int i;

    px[0] = nave.x + 15 * c;
    py[0] = nave.y + 15 * s;
    px[1] = nave.x - 10 * c - 9 * s;
    py[1] = nave.y - 10 * s + 9 * c;
    px[2] = nave.x - 10 * c + 9 * s;
    py[2] = nave.y - 10 * s - 9 * c;
    px[3] = nave.x;
    py[3] = nave.y;

    //percorre a lista de asteroides e verifica se algum dos pontos da nave esta em um asteroide
    for (a = emJogo; a != NULL; a = a->prox) {
        for (i = 0; i < 4; i++) {
            if (pontoDentro(a, px[i], py[i])) {
                return 1;
            }
        }
    }
    return 0;
}
//}
//{ Fila de disparos

void enfileiraDisparo(FilaDisparos *f, Disparo *d)
{
    d->prox = NULL;
    if (f->fim == NULL) {
        f->inicio = d;
    } else {
        f->fim->prox = d;
    }
    f->fim = d;
    f->tamanho++;
}

Disparo *desenfileiraDisparo(FilaDisparos *f)
{
    Disparo *d = f->inicio;
    if (d == NULL) {
        return NULL;
    }
    f->inicio = d->prox;
    if (f->inicio == NULL) {
        f->fim = NULL;
    }
    f->tamanho--;
    d->prox = NULL;
    return d;
}
// atira na direção que a nave estiver apontando
void atira()
{
    Disparo *d = (Disparo *) malloc(sizeof(Disparo));
    d->direcao = nave.direcao;
    d->x = nave.x;
    d->y = nave.y;
    enfileiraDisparo(&filaDisparos, d);
}

// Cada disparo sai da fila e anda, se não acertou nada, volta ao final dela
void processaDisparos()
{
    int i, n = filaDisparos.tamanho;
    Disparo *d;
    Asteroide *a, *alvo;


    for (i = 0; i < n; i++) {

         d = desenfileiraDisparo(&filaDisparos);
        d->x += cos(RAD(d->direcao)) * VEL_DISPARO;
        d->y += sin(RAD(d->direcao)) * VEL_DISPARO;

        alvo = NULL;
        //percorre a lista de asteroides para verificar se algum tem um disparo dentro
        for (a = emJogo; a != NULL && alvo == NULL; a = a->prox) {

            if (pontoDentro(a, d->x, d->y)) {
                alvo = a;

            }
        }

        if (alvo != NULL) {// se tiver o asteroide foi atingido

            atingeAsteroide(alvo);
            free(d);

        } else if(d->x < 0 || d->x > LARGURA || d->y < 0 || d->y > ALTURA){//se saiu da tela

            free(d);

        } else {
            enfileiraDisparo(&filaDisparos, d);
        }
    }
}
//}
// Atualização

void atualiza(int valor)
{
    Asteroide *a;

    tempoJogo += FRAME_MS;

    if (estado != JOGANDO) {
        glutPostRedisplay();
        glutTimerFunc(FRAME_MS, atualiza, valor);
        return;
    }

    if (filaEspera.inicio == NULL && emJogo == NULL){
            estado = VITORIA;
    }
    // asteroides que o momento de entrar chegou saem da fila e entram na lista
    while (filaEspera.inicio != NULL && filaEspera.inicio->tempoEntrada <= tempoJogo) {
        insereEmJogo(desenfileiraAsteroide(&filaEspera));
    }

    if (teclaEsq) {
        nave.direcao += GIRO_NAVE;
    }
    if (teclaDir) {
        nave.direcao -= GIRO_NAVE;
    }
    //descobre a direcao em radianos, e acelera a nave
    if (teclaCima) {
        nave.vx += cos(RAD(nave.direcao)) * ACELERACAO;
        nave.vy += sin(RAD(nave.direcao)) * ACELERACAO;
    }
    nave.vx *= ATRITO;
    nave.vy *= ATRITO;
    nave.x += nave.vx;
    nave.y += nave.vy;
    contorna(&nave.x, &nave.y, 10);

    processaDisparos();
    //move os asteroides
    for (a = emJogo; a != NULL; a = a->prox) {
        a->x += cos(RAD(a->direcao)) * VEL_ASTEROIDE;
        a->y += sin(RAD(a->direcao)) * VEL_ASTEROIDE;
        //se passarem de uma borda, reaparecem na oposta
        contorna(&a->x, &a->y, a->raio);
    }
    //se a nave encostou em um asteroide, perdeu
    if (naveColidiu()) {
        estado = DERROTA;
    }
    glutPostRedisplay();
    glutTimerFunc(FRAME_MS, atualiza, valor);
}

// Escreve um texto na posição (x, y) da tela
void desenhaTexto(float x, float y, char *texto)
{
    glRasterPos2f(x, y);
    while (*texto != '\0') {
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, *texto);
        texto++;
    }
}
// Desenha a tela

void display()
{
    Asteroide *a;
    Vertice *v;
    Disparo *d;
    char texto[50];
    float c = cos(RAD(nave.direcao)), s = sin(RAD(nave.direcao));
    //limpa a tela de preto a cada att
    glClear(GL_COLOR_BUFFER_BIT);
    //desenhos todos em branco, nave, tiros e asteroides
    glColor3f(1, 1, 1);
    //desenha todos os asteroides que estão no jogo
    for (a = emJogo; a != NULL; a = a->prox) {
        glBegin(GL_LINE_LOOP);
        for (v = a->forma; v != NULL; v = v->prox) {
            glVertex2f(a->x + v->x, a->y + v->y);
        }
        glEnd();
    }
    //desenha os disparos que estão na tela
    glPointSize(3);// 3 pixeis de tamanho
    glBegin(GL_POINTS);
    for (d = filaDisparos.inicio; d != NULL; d = d->prox) {
        glVertex2f(d->x, d->y);
    }
    glEnd();
    //desenha a nave
    glBegin(GL_LINE_LOOP);
    glVertex2f(nave.x + 15 * c, nave.y + 15 * s);
    glVertex2f(nave.x - 10 * c - 9 * s, nave.y - 10 * s + 9 * c);
    glVertex2f(nave.x - 10 * c + 9 * s, nave.y - 10 * s - 9 * c);
    glEnd();

    //pontuação no canto superior esquerdo
    sprintf(texto, "Pontos: %d", pontos);
    desenhaTexto(10, ALTURA - 25, texto);
    //mensagem de fim de jogo
    if (estado == DERROTA) {
        desenhaTexto(LARGURA / 2 - 60, ALTURA / 2, "FIM DE JOGO");
    } else if (estado == VITORIA) {
        desenhaTexto(LARGURA / 2 - 60, ALTURA / 2, "VOCE VENCEU");
    }
    glutSwapBuffers();
}
//ajusta o desenho quando a janela muda de tamanho
void redimensiona(int w, int h)
{
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, LARGURA, 0, ALTURA, -1, 1);
    glMatrixMode(GL_MODELVIEW);
}

//{ Teclado

void teclado(unsigned char tecla, int x, int y)
{
    if (tecla == ' ' && estado == JOGANDO) {
        atira();
    }
}

void especial(int tecla, int x, int y)
{
    if (tecla == GLUT_KEY_LEFT) {
        teclaEsq = 1;
    } else if (tecla == GLUT_KEY_RIGHT) {
        teclaDir = 1;
    } else if (tecla == GLUT_KEY_UP) {
        teclaCima = 1;
    }
}

void especialSolto(int tecla, int x, int y)
{
    if (tecla == GLUT_KEY_LEFT) {
        teclaEsq = 0;
    } else if (tecla == GLUT_KEY_RIGHT) {
        teclaDir = 0;
    } else if (tecla == GLUT_KEY_UP) {
        teclaCima = 0;
    }
}
//}
int main(int argc, char **argv)
{
    int i;

    srand(time(NULL));
    //nave nasce no meio, apontando pra cima
    nave.x = LARGURA / 2;
    nave.y = ALTURA / 2;
    nave.direcao = 90;

    // fila com a configuração de cada asteroide e o momento em que entra em jogo
    for (i = 0; i < QTD_ASTEROIDES; i++) {
        enfileiraAsteroide(&filaEspera, criaAsteroide(i * TEMP_SPAWN));
    }

    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(LARGURA, ALTURA);
    glutCreateWindow("Asteroids");
    glClearColor(0, 0, 0, 1);
    //registra as funções que o glut chama para cada evento
    glutDisplayFunc(display);
    glutReshapeFunc(redimensiona);
    glutKeyboardFunc(teclado);
    glutSpecialFunc(especial);
    glutSpecialUpFunc(especialSolto);
    glutIgnoreKeyRepeat(1);//segurar espaço não dispara multiplos tiros
    glutTimerFunc(FRAME_MS, atualiza, 0);

    glutMainLoop();
    return 0;
}
