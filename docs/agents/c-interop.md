# Interoperabilidade C

`import "C"` registra o bloco `#C`. O conteúdo do bloco é inserido como C e precisa obedecer às regras e assinaturas C. Use wrappers Nell para expor tipos e operações de maneira verificável. Consulte `libs/C.nell`, `libs/stdio.nell`, `libs/stdlib.nell` e `examples/presentation/12_bloco_c.nell`.

```nell
import "C"

#C { #include <stdio.h> }

func mostrar(valor: int) {
    #C { printf("%d\n", valor); }
}

func main() -> int {
    mostrar(42)
    return 0
}
```

Headers declaram funções e tipos externos para o compilador C. Use `#C` para chamadas C e wrappers Nell para expor as operações necessárias. Structs Nell não são automaticamente intercambiáveis com structs C de mesmo nome. Converta campos explicitamente ou mantenha um ponteiro opaco, como fazem os wrappers em `libs/raylib.nell`. Verifique tamanhos, sinal, alinhamento, representação de enums e validade dos casts. Buffers e ponteiros precisam permanecer válidos durante todo o uso pelo C.

Para vincular dependências, passe flags de compilação com `--cflag` e argumentos após o arquivo gerado com `--carg`, por exemplo `--carg -lm`. Pode-se gerar C com `-o arquivo.c` e compilar manualmente com flags e bibliotecas adequadas. `--c-out arquivo.c` mantém o intermediário quando Nell também compila o executável.

O transpilador reconhece `NellCallbackFn` para a API de blocos `#run`, e rejeita passar uma função sobrecarregada nesse contexto. Veja `transpiler/blocks/run_block.c` e `transpiler/sema.c`. Suporte geral a callbacks tipados para bibliotecas de aplicação não foi verificado. Implemente adaptações no C quando necessário e confirme assinatura, convenção de chamada e duração dos dados.

Defina explicitamente quem libera cada ponteiro e use a função de liberação correspondente à biblioteca que o alocou. Falhas dentro de `#C` podem somente aparecer na compilação C ou em execução.
