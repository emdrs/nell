# Linguagem Nell

Nell é uma linguagem baseada em C, com funções, structs, métodos, extensões e interoperabilidade C. Arquivos `.nell` podem importar outros módulos e bibliotecas em `libs/`. Consulte `examples/presentation/` e `tests/` para exemplos executáveis e limites da implementação.

## Declarações e tipos

Use `var a: int = 1`, `var b := 2`, `let c: int = 3` ou `let d := 4`. Literais de string são emitidos como `char *`. Tipos reconhecidos incluem `void`, `bool`, `char`, `int`, `float`, `double`, `i8`, `i16`, `i32`, `i64`, `u8`, `u16`, `u32`, `u64`, `isize` e `usize`. Arrays usam `int[3]` ou `int[]` com inicializador. Um parâmetro pode receber `int[]`. Ponteiros usam `int *`, `&valor`, `*ponteiro` e casts no estilo `(int *) valor`. Ponteiros de função usam a sintaxe `(int, float) -> void`, com tipo de retorno obrigatório após `->`; `NULL` é o literal de ponteiro nulo.

Expressões incluem aritmética, `%`, comparações, `!`, `&&`, `||`, atribuições compostas e incremento. Use parênteses quando a precedência não estiver clara. Consulte `tests/03_expressions/`, `tests/56_fixed_types_and_bool/` e `tests/61_arrays_and_indexing/`.

## Controle e funções

```nell
func soma(a: int, b: int = 2) -> int { return a + b }

func main() -> int {
    var total := soma(b: 3, a: 1)
    for i, 0..2 { total += i }
    while total < 10 { total++ }
    if total == {
        case 10 { return 0 }
        case { return 1 }
    }
}
```

`if` também aceita `else if` e `else`. Em `for inicio..fim`, os extremos são inclusivos e o iterador implícito é `it`, com `it2` em laços aninhados. `break` e `continue` são suportados. Funções podem ter parâmetros padrão, argumentos nomeados e sobrecargas. Consulte `tests/13_for/`, `tests/72_named_args/` e `tests/85_switch_case/`.

## Structs, enums e módulos

Campos têm tipos e podem ter valores padrão. Construa com `Ponto(1, 2)` ou `new Ponto(1, 2)`. Métodos recebem `self` implicitamente e `mutating func` permite modificá-lo. `extension` acrescenta métodos e constantes. Há herança de structs e sobrecarga de operadores. Enums usam membros como `.UP` quando o contexto identifica o tipo. Veja `examples/presentation/07_structs_metodos.nell`, `08_heranca.nell`, `09_extensoes.nell` e `10_enums_ponto.nell`.

`import "math" as m` acessa uma biblioteca, enquanto `import "helpers/geo.nell" as geo` importa outro módulo relativo ao arquivo atual. Imports são globais. Consulte `tests/37_imports/` e `tests/38_imports_namespace/`.

`#run` executa código durante a transpilação e pode configurar o compilador ou registrar blocos nomeados. `#C` insere C e requer `import "C"`. Veja `examples/presentation/12_bloco_c.nell` e `13_bloco_run.nell`. Execute fontes desconhecidas somente após inspecionar seus blocos de transpilação.

## Limites

Não há suporte verificado para generics, exceções, ownership automático ou coleções dinâmicas integradas. Use códigos de retorno e APIs C quando necessário. Visibilidade e callbacks arbitrários de aplicação não foram estabelecidos como recursos gerais. Consulte os testes e a implementação antes de depender deles. `language.md` contém sintaxe de switch e promessas de destruição automática divergentes da implementação observada.
