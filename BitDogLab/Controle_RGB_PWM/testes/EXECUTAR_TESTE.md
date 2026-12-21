Execute na raiz do projeto em terminal com GCC para host:

```sh
gcc -std=c11 -Wall -Wextra -Werror -Iinc src/controle_rgb.c testes/teste_controle.c -o teste_controle
./teste_controle
```

O teste verifica os oito estados, prioridade, saturação e memória.
As tarefas FreeRTOS precisam de compilação ARM e teste físico.
