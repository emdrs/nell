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
var nome := valor;      // Inferência de tipo (resolvida no analisador semântico)

var num := 10     // Entende que é int
var num: i64 = 10 // Especifica que é int 64 bits

# Expressões

Inicializadores aceitam expressões com `+`, `-`, `*`, `/`, `>`, `>=`, `<`,
`<=`, `==`, `!=` e o operador unário `!`. Parênteses agrupam operações.
Incremento e decremento podem aparecer antes ou depois do identificador:
`++a`, `a++`, `--a` e `a--`.
A precedência, da maior para a menor, é: `!` e sinais unários, `*` e `/`,
`+` e `-`, comparações e, por fim, `==` e `!=`.

var resultado = (a + b) * 2;
var valido = !pronto;

# Constantes

let nome: tipo = valor
let nome := valor // Tipo inferido

# Ponteiros

var nome: tipo* = valor
var num: int* = alloc(int, 3)

# Alguns tipos

- int
- float
Talvez variações: i32, f16...
- str

## Arrays
nome: tipo[tamanho]
nome: int[3] = [10, 20, 30]
nome := [10, 20, 30]

## Lista dinâmica

nome: [tipo]
nome := [valores]
nome := [10, 20, 30]

## Dicionário

nome: [tipo chave: tipo valor] = [chave: valor ...]
nome: [str: int] = ["a": 10, "b": 20]
nome := [chave: valor ...]
nome := ["a": 10, "b": 20]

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

0 e 1 inclusivos; `it` existe no escopo do laço
for inicio..fim { }
for 0..1 { }
for i : 0..1 { } // futuro: iterador nomeado
for i : 0..1..1 { } // futuro: step

while condicao { }

Variáveis usadas somente no escopo
while playing := true { }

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

    // Em c injeta um parametro no início que é um ponteiro de Pessoa
    func falar(mensagem: str) {
        print(self.nome, ": ", mensagem)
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
pessoa2->falar("Opa")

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
