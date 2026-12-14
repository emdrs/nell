# Características

Nome da linguagem: Nell
Extensão de arquivo: .nell

Esse projeto é uma linguagem de programação baseada em C, isso é um tradutor,
que converte para C e depois compila para código de máquina com algum
compilador, como o gcc. Muitas coisas podem ser delegadas para C, como ordem de
precedência.

# Comentários

// Comentário de linha unica
/*
    Comentário
    de
    múltiplas
    linhas
*/

# Variáveis

var nome: tipo;         // Sem inicialização
var nome: tipo = valor; // Com inicialização

## inferência de tipo
var nome := valor;      // Inferência de tipo (resolvida no analisador semântico)

var num := 10          // Entende que é int
var num: double = 10.0 // Especifica que é double e não float

# Expressões

Expressões aceitam `+`, `-`, `*`, `/`, `>`, `>=`, `<`, `<=`, `==`, `!=` e o
operador unário `!`. Parênteses agrupam operações.
Incremento e decremento podem aparecer antes ou depois do identificador:
`++a`, `a++`, `--a` e `a--`.

var resultado = (a + b) * 2;
var valido = !pronto;

Ordem de precedência será resolvida por C.

# Constantes

let nome: tipo = valor
let nome := valor // Tipo inferido

# Ponteiros

var nome: tipo* = valor
var num: int* = alloc(int, 3) // função de uma lib da linguagem

# Alguns tipos

- int
- float

## Arrays
nome: tipo[tamanho]
nome: int[3] = [10, 20, 30]
nome := [10, 20, 30]

# Condicionais

if condicao { } else if condicao { } else { }
if a == 10 { } else if a == 5 { } else { }

// Switch case

if variavel {
    case caso { }
    case _ { } // Default
}

if num {
    case 10 { }
    case _ { }
}

# Repetição

for inicio..fim { }
0 e 1 inclusivos; `it` existe no escopo do laço (em laços implícitos aninhados: `it`, `it2`, `it3`, ...)
for 0..1 { it }
for i, 0..1 { i } // iterador nomeado (não incrementa itN)

while condicao { }

break    // Sai do laço
continue // Pula a iteração

# Funções

return // Retorna valor ou sai

func nome(parametros) -> retorno { }
func nome(parametros) { } // Sem retorno (void)
func soma(a: int, b: int) -> int { return a + b; }

// Parâmetros com valor padrão em funções
func soma(a: int, b: int = 20) -> int { return a + b; }
soma(10) // vira soma(10, 20)

// Sobrecarga: a assinatura dos parâmetros seleciona a implementação
func converter(valor: int) -> int { return valor; }
func converter(valor: float) -> float { return valor; }

## Execução

soma(10, 5)

// Parametros nomeados

soma(b: 10, a: 20)
soma(10, c: 10)

# Structs

// A palavra-chave struct é usada apenas na declaração.
// Como tipo, usa-se somente o nome: var v: nome;
struct nome {
    variavel: tipo = valor; // valor inicial antes do construtor

    // Construtor chamado automaticamente ao declarar uma variável
    func init(parametros com default) {
        self.variavel = valor;
    }

    // Destrutor chamado automaticamente no fim do escopo
    func destruir() {
    }
}

// Se init existir, ele é chamado com os defaults dos parâmetros.
// Se destruir existir, ele recebe o ponteiro da variável no fim do bloco.
// Campos sem default são inicializados como zero pelo C.

## Métodos

struct Pessoa {
    nome: str;
    idade: int = 10 // Valor inicializado antes do construtor

    let DONO := Pessoa("Borges", 25)

    // Em c injeta um parametro no início que é um ponteiro de Pessoa (const por padrão)
    func falar(mensagem: str) {
        print(self.nome, ": ", mensagem)
    }

    // Métodos que alteram self exigem o modificador mutating
    mutating func fazer_aniversario() {
        self.idade += 1
    }
}

// Métodos podem ser sobrecarregados pelos parâmetros
struct Valor {
    func converter(valor: int) -> int { return valor; }
    func converter(valor: float) -> float { return valor; }
}

# Sobrecarga de operadores

// Operadores são funções com o símbolo no lugar do nome
func + (Vector2 a, Vector2 b) -> Vector2 {
    return a;
}
func * (Vector2 a, float n) -> Vector2 { return a; }
func / (Vector2 a, float n) -> Vector2 { return a; }
func == (Vector2 a, Vector2 b) -> int { return 0; }
func - (Vector2 value) -> Vector2 { return value; }
func ! (Vector2 value) -> Vector2 { return value; }

// Supondo
func teste(pessoa: Pessoa) { }
teste(Pessoa.DONO)
// Pode-se executar
teste(.DONO)

## Instancia

struct(parametros)

pessoa1 := Pessoa("Emanuel")

// Ponteiro

pessoa2 := new Pessoa("Manel")

pessoa1.falar("Oi")
pessoa2.falar("Opa")

# Conversões (casting)

pessoa3 := (*Pessoa) alloc(Pessoa, 10)

# Enumeradores

enum Nome {
    valores
}

enum HTTPMethods {
    GET;
    POST;
    PUT;
    DELETE;
    OPTIONS;
}

## Uso

metodo: HTTPMethods = .GET // ou HTTPMethods.GET

# Imports

import "stdio"            // biblioteca nativa (libs embutidas)
import "math"             // math, stdlib, string
import "pasta/lib.nell"   // arquivo .nell (caminho relativo ao arquivo atual)

// Caso tenha conflito de nomes:
import "math" as m
import "stdio" as stdio

m.sqrt(4.0)
stdio.print("oi")

// Observações:
// - import só é permitido no escopo global (nível 1)
// - imports duplicados são ignorados
// - imports circulares são permitidos

# Blocos nomeados

#nome { regras do bloco nome }

#run {
    func lexer_func(code: char *, tokens: TokenList \*) { }
    func parser_func(tokens: TokenList \*) { }
    func sema_func(nodes: NodeList \*) { }

    api.add_named_block("name", lexer_func, parser_func, sema_func)
}
