# Diagnóstico e validação da candidata 0.58

## Conclusão e alcance

Em 22/12/2026 foram reproduzidas as duas mensagens relatadas por Joel usando um lote sintético interrompido e um rascunho preenchido. O mesmo estado apresentou o mesmo comportamento nas versões 0.55 e 0.57. O código de lote/recuperação (`native_batch.h`, `journal_store.h`, `batch_model.h`) não mudou entre essas duas versões. Não foi identificada a causa que interrompeu o lote original de Joel; não há evidência suficiente para atribuí-la à atualização 0.57.

Dois problemas de uso foram confirmados no Money real e tratados na candidata:

1. **Novo não significa Número vazio.** Na conta corrente, o Money abriu Novo com `23/12/2027` preenchido automaticamente. O restante dos campos estava vazio. A exigência estrita de formulário vazio impedia recuperar o lote mesmo após clicar em Novo. A 0.58 oferece confirmação, com Não como padrão, para limpar somente o Número desse novo rascunho. Antes de limpar, revalida editor, conta, base, Número original e demais campos vazios. Uma transação existente ou um rascunho com outros dados não recebe essa preparação.
2. **Autocompletar copia metadados antigos.** Ao digitar um fornecedor já usado e sair do campo, o Money copiou o Memo da última parcela, incluindo `[P99:...]`. Na 0.57 uma nova compra era recusada por essa identificação. Isso ocorreu antes de criar um novo diário: não comprova a origem do lote pendente relatado. Na 0.58, somente para uma nova compra verificada e sem pendência, remove-se do Memo da nova compra um único sufixo técnico válido; o texto humano é preservado e o novo lote recebe outro ID. Marcadores inválidos, ambíguos ou inseridos no meio do texto permanecem bloqueados. Nenhuma transação anterior é reescrita.

Os avisos de pendência agora identificam o fornecedor e as quantidades do controle e explicam como preparar a recuperação. O bloqueio de novas compras na conta enquanto existe pendência foi preservado, assim como a pergunta obrigatória para uma parcela de resultado incerto. Não há exclusão, migração automática ou liberação forçada de diários.

## Ambiente

Windows 11 de 64 bits, Money 99 PT 7.00.0723 x86, instalação de teste com o executável recebido anteriormente de Joel e componentes na pasta System. O lançador e o instalador reais foram usados. Dados financeiros: cópias de uma base sintética local, sem acesso à base de Joel.

A bancada usa desktop oculto e AppData/LocalAppData descartáveis, confirmados pelo local dos backups, configuração e diários. Isso isola os dados de usuário da extensão; não é um novo usuário/logon Windows completo. A chave HKCU do Money é exportada antes e restaurada ao terminar. Ao terminar, a exportação da chave do Money ficou idêntica à original e o hash da base sintética fonte permaneceu inalterado. Os processos do Money de teste são silenciados por sessão de áudio, sem mudar o volume global. Encerramentos forçados restringem-se ao executável e ao PID dentro da bancada.

## Testes

- Compilação x86 `/W4 /WX` e `build.cmd` completos: cálculo, datas, prévia, exibição, controles nativos, navegação/rascunhos, conciliação, integração, recuperação, lançador e instalador.
- Novos testes de sufixos válidos, Unicode, Memo vazio, marcadores incompletos/duplicados e texto posterior. Testes de nova compra com metadados herdados, bloqueio por pendência antes da normalização, proteção do rascunho, recusa da limpeza de Número e alteração do Número durante a confirmação.
- Integração adicional: todas as parcelas aceitas, diário em `confirmed/count`, com finalização interrompida. A recuperação apenas concluiu o diário, sem novo envio de parcelas.
- Testes do lançador executados também com as três referências reais de executável: instalação local, mídia original e cópia de Joel; componentes ausentes, alterados, divergentes e DLLs na raiz/System.
- Na 0.57: três parcelas normais no cartão e três na corrente. Autocompletar com Memo técnico reproduziu o bloqueio de compra nova, sem modificar o diário existente.
- Na 0.57: interrupção real do processo após duas confirmações de um lote de doze. Ao reabrir, as duas parcelas persistiram. Compra nova de outro fornecedor foi bloqueada; abrir opções com rascunho preenchido reproduziu o segundo aviso e preservou o rascunho. Cancelar esse rascunho e usar Novo vazio abriu a recuperação.
- Na 0.55: o mesmo diário pendente produziu os mesmos avisos; a conferência abriu com Novo vazio e seu cancelamento não enviou parcelas. Reinstalar a versão anterior não apagou o estado pendente.
- Primeira compilação candidata: confirmação perdida foi simulada no diário de teste (duas parcelas realmente aceitas, somente uma confirmada no diário, fase `attempt`). Cancelar preservou o diário. Após reconhecer a segunda parcela já existente, cancelar o resumo também não enviou nada. A retomada gravou só dez restantes. As doze foram conferidas individualmente no editor nativo após reiniciar, com identificadores distintos.
- Compilação final: interrupção real antes da primeira gravação deixou `prepared/0`. Novo apresentou Número automático. Não preservou todos os campos e o diário; Sim limpou somente Número, mantendo Data e demais campos. Cancelar o resumo preservou o diário. Simulando `attempt/0` com a parcela realmente ausente, a decisão Não após conferência permitiu gravar exatamente três, verificadas após reiniciar.
- Compilação final: interrupção após uma parcela realmente aceita, seguida de simulação de confirmação perdida no diário. Um fornecedor com autocompletar não contornou a pendência e seu Memo não foi alterado. Reconhecer a parcela já gravada enviou somente duas restantes; exatamente três foram conferidas após reiniciar.
- Nova compra com fornecedor sugerido: a conferência cancelada não modificou diários. A compra aprovada manteve o texto do Memo, recebeu ID novo e não exigiu limpar o Memo manualmente. Compra com fornecedor novo em conta corrente também passou; registros conferidos pelo editor nativo após reiniciar.
- Regressão da conciliação: seis valores, incluindo `123.456.789.012,46` e diferença `-1.200,01`, preservados em 800×600 e maximizada; barra de 227 px, rótulos/valores na mesma linha e posições verticais nativas preservadas. Navegação para o início das contas e rolagem verificadas. Os módulos de ordenação, conciliação e exibição não foram alterados nesta candidata.
- `diagnosticar-lotes.ps1`: saída sanitizada em diários sintéticos válidos e corrompidos; nenhuma divulgação de nomes, conta, Memo, datas ou valores; hashes dos arquivos de entrada permaneceram iguais. O resumo não atesta a integridade da base nem a presença de parcelas no Money.

As contagens de novas linhas foram verificadas pela variação do limite de rolagem do registro e pela abertura dos lançamentos no editor nativo; não apenas pela mensagem de conclusão ou pelo diário. A perda de confirmação foi uma injeção explícita de falha nos diários de teste, após conferir o prefixo realmente salvo, e não um evento observado no cliente.

## Recuperação segura e próximos passos

Se o Money do cliente está funcionando, não refazer compras, apagar diários ou restaurar uma base antiga para tentar reproduzir o erro. A candidata deve ser avaliada internamente antes de qualquer envio.

Se a pendência reaparecer, preservar uma cópia do arquivo financeiro e dos diários antes de uma recuperação. Conferir a movimentação e o lote da conta correta. Cancelar somente o rascunho atual, abrir Novo na aba de débito e usar o botão ... com os campos indicados vazios. Na candidata, se apenas Número estiver preenchido, a limpeza depende de confirmação. Na versão anterior esse Número precisa ficar vazio para o formulário ser aceito.

Na pergunta de parcela incerta, responder Sim somente se a parcela indicada constar exatamente uma vez; Não somente após verificar que ela está ausente. Na dúvida, Cancelar e preservar os dados. Não iniciar outro lote da compra inteira. Só confirmar as restantes depois de conferir o resumo e as parcelas já aceitas.

Se for necessário investigar o episódio original, o insumo inicial mínimo é o resumo sanitizado de `diagnosticar-lotes.ps1`, versão do programa e sequência de passos. Não é necessário solicitar a base financeira integral agora. Se o diário antigo já foi substituído por compras concluídas, o resumo atual pode não permitir reconstruir o episódio anterior.

## Limites e ensaios invalidados

Não foi feito teste no PC de Joel nem em sua base, nem confirmada a causa da primeira interrupção. A proteção depende de conferência humana quando o resultado da gravação é incerto. Capturas e ações do Money foram executadas no desktop oculto, a 100% de escala; outras configurações visuais não foram certificadas. O campo Parcelas continua sujeito ao espaço disponível do editor; lançamentos foram testados maximizados.

Uma execução inicial da suíte falhou ao restaurar o desktop do teste de contas (`SetThreadDesktop`), depois das verificações funcionais; a execução isolada passou e duas execuções completas posteriores passaram. Não foi alterado o código de contas para ocultar essa falha. Houve um ensaio de recuperação inicialmente barrado pelo Número automático, que revelou o problema corrigido. Um teste da conciliação referenciou um arquivo de baseline com nome incorreto; o caminho da bancada foi corrigido e o caso foi repetido. Esses ensaios não são contados como aprovações.

## Build candidata

Versão: 0.58, para teste interno; não enviada ao cliente e sem alteração da instalação de uso do computador.

- Instalador SHA-256: `a6a68bad259e792c18fe44089112758ba391a31636b2a9c74b3b4b0b27a99344`
- DLL instalada e compilada SHA-256: `f9d5f24bf28db1557a046fa34d11b26f9c7adc6049b77fb7bd1f32df470b69bf`

O formato do diário permanece v4, com leitura dos formatos anteriores. Não foi gerada uma migração de base financeira. A análise anterior da Bitdefender foi para o lançador 0.51 e não certifica esta candidata.
