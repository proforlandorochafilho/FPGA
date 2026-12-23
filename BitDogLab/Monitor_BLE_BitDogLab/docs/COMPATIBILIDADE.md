# Ficha de compatibilidade BLE

Copie a ficha para documentar um modelo. Informe qual caminho funcionou e onde o ensaio parou. Um dispositivo detectado pode não aceitar a conexão, e uma assinatura aceita ainda pode ficar sem amostras.

## Modelo de registro

| Informação | Preencher sem dados pessoais |
| --- | --- |
| Fabricante, nome comercial e variante | |
| Versão de firmware do aparelho | |
| Versão do projeto e modo escolhido | Inventario ou Monitor |
| Função de compartilhamento e menu usado | |
| Modo necessário para transmitir | Repouso, pré-treino, atividade ou outro |
| Conexão com o celular no momento do teste | Ativa, suspensa ou desativada |
| Anúncio BLE | CON, DIR, NCON, VELHO ou ausente |
| Conexão estável por 5 s | Sim ou não |
| Descoberta | Completa, parcial ou não iniciada |
| Serviço 180D e característica 2A37 no mesmo serviço | Sim, não ou inconclusivo |
| Propriedade NOTIFY em 2A37 | Sim, não ou inconclusivo |
| Configuração de notificações | Sucesso, erro e código, ou não testada |
| Medições novas de BPM | Sim, não ou não testado |
| Leitura da bateria por 180F e 2A19 | Sim, não ou não testado |
| Pareamento ou autorização exigidos | Método solicitado pelo aparelho |
| Perda de contato ou interrupção das amostras | Comportamento do visor |
| Desconexão por JOY e nova conexão | Resultado |
| Conclusão e limitações | |
| Manual ou documentação pública | Link do fabricante |

## Roteiro de bancada

1. Consulte o manual e registre o firmware. Comece com a pulseira próxima da BitDogLab, sem outros aplicativos tentando conectar.
2. Confira o relatório no modo normal. Se existir compartilhamento de frequência cardíaca por Bluetooth, ligue-o e repita a descoberta com JOY.
3. Se aparecer B LER BPM, pressione B e verifique a confirmação da assinatura. Observe se o contador de notificações aumenta ao longo de pelo menos um minuto. Compare a tendência com o mostrador do dispositivo.
4. Se possível, interrompa a transmissão pelo menu do próprio relógio. Informe se houve desconexão, aviso de perda de contato ou indicação de dados atrasados. Ao retomar, repita a conexão pelo procedimento do manual.
5. Encerre com JOY. Registre a última etapa concluída. Não restaure o aparelho para tentar obter um resultado diferente.

## Critérios para registrar o resultado

- **Detectado** indica a presença de anúncio BLE identificável.
- **Conectado** indica que o enlace se manteve durante a janela de observação.
- **Serviço identificado** exige verificar UUID, característica e propriedades.
- **Assinatura aceita** exige a conclusão da configuração do CCCD com sucesso.
- **BPM recebido** exige que a placa decodifique medições novas. Informe se houve apenas uma ou se houve continuidade.

Não compartilhe MAC, identificadores de conta, número de série, QR Code, chaves, arquivos de backup, fotos com identificadores ou dados biométricos. Use valores sintéticos se precisar demonstrar o formato de um relatório.

[Voltar ao guia](../README.md)
