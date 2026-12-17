# Desenvolvimento de aplicações Nell

Nell transpila arquivos `.nell` para C e pode compilar o resultado com um compilador C. Consulte os exemplos e testes antes de escolher uma sintaxe ou API. `language.md` contém descrições desatualizadas e não deve prevalecer sobre testes e implementação.

## Regras

- Não invente sintaxe, recursos ou APIs, nem presuma suporte por analogia com outras linguagens.
- Prefira código Nell idiomático. Em caso de dúvida, consulte os guias abaixo, exemplos, testes e implementação.
- Use interoperabilidade C quando necessário. Investigue se falhas pertencem à aplicação, biblioteca, transpilador ou compilador C.
- Não altere o transpilador para contornar dificuldades da aplicação sem autorização explícita.
- Não edite C gerado. Corrija a fonte Nell e gere-o novamente.
- Cuide da propriedade da memória e libere recursos conforme suas APIs.
- Valide mudanças por transpilação, compilação C e testes apropriados.

## Referência rápida

```nell
import "stdio"

func main() -> int {
    let limite := 3
    var soma := 0
    for i, 1..limite { soma += i }
    print_int(soma)
    return 0
}
```

`var` permite atribuição e `let` declara uma constante. Tipos explícitos usam `var n: int = 1` e inferência usa `var n := 1`. Laços `for` incluem ambos os limites. Structs usam métodos com `self` e métodos que alteram `self` exigem `mutating`. Acesso a membro usa `.`, inclusive em ponteiros. Imports são globais e caminhos `.nell` são relativos ao módulo importador.

## Compilar e verificar

Execute na raiz do repositório. É necessário um compilador C acessível como `cc`.

```sh
./build.sh
./build/nell --help
./build/nell examples/presentation/12_bloco_c.nell -o build/example.c
cc build/example.c -o build/example
./build/example
./build/nell examples/raylib_demo.nell --c-out build/demo.c -o build/demo
./tests/run.sh
```

Uma saída terminada em `.c` gera somente C. `--emit-c` usa `out.c` por padrão. `--keep-c` preserva o intermediário e `--c-out` escolhe seu caminho. Para compilar e executar diretamente, use `./build/nell arquivo.nell -o build/app` e `./build/app`. Use `--cc`, `--cflag` e `--carg` para configurar o compilador e a vinculação. A suíte compara saída C e erros esperados, portanto também compile e execute aplicações relevantes.

Para investigar erros, leia o diagnóstico Nell, preserve o C com `--c-out` e examine o diagnóstico do compilador C. Confira headers, flags, bibliotecas e a origem de recursos. Não corrija diretamente o intermediário.

## Consultas

- [Linguagem](docs/agents/language.md) e `examples/presentation/`.
- [Memória](docs/agents/memory.md) e `tests/59_stdlib_alloc_sizeof/`, `tests/83_new_struct/`.
- [Interoperabilidade C](docs/agents/c-interop.md) e `examples/presentation/12_bloco_c.nell`.
- [Raylib](docs/agents/raylib.md), `libs/raylib.nell` e `examples/raylib_demo.nell`.
- `tests/` contém casos positivos e diagnósticos negativos. `transpiler/lexer.c`, `parser.c`, `sema.c`, `codegen.c` e `module.c` definem o comportamento atual.
