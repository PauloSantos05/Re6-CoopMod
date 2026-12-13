# Resident Evil 6 · Parceiro IA no cooperativo local

Mod experimental para Windows e Resident Evil 6 Steam 1.0.6.165. Aplica ao segundo jogador dois estados usados pelo parceiro IA enquanto o jogo continua lendo seu controle nativo.

## Uso

1. Inicie uma campanha local com dois jogadores e espere ambos entrarem em cena.
2. Execute Ativar-Coop-Nativo.cmd e mantenha a janela aberta.
3. Para restaurar os estados na mesma cena, execute Desativar-Coop-Nativo.cmd.

O script verifica o hash do executável e identifica P2 pela segunda câmera. Se a cena mudar e o script encerrar, ative novamente quando os dois personagens estiverem carregados.

Movimento e mira foram testados em uma cena. Dano, munição, itens, comportamento automático e compatibilidade com todas as campanhas ainda estão em avaliação.

## Atalhos no jogo

Com o RE6 fechado, copie RE6.CoopHotkey.asi para a pasta scripts da instalação Steam com o loader ASI instalado. Abra o jogo e inicie uma campanha local com dois jogadores. Use esta opção separadamente dos scripts de ativação manual.

- F10 alterna os estados de parceiro IA no P2.
- F11 ou L3 + R3 juntos alternam o personagem e a câmera inferior entre P2 e os parceiros extras presentes na fase. Solte os analógicos antes de pressionar novamente.
- Com um controle de PS4 apresentado ao jogo via XInput, o módulo verifica os quatro slots e seleciona o controle conectado. Com vários controles, usa a associação disponível para P2.

F11 foi confirmado na fase com quatro personagens. A correção de detecção do controle foi compilada e instalada. O teste físico de L3 + R3 nessa versão ainda está pendente.

Para remover os atalhos, feche o jogo e remova RE6.CoopHotkey.asi da pasta scripts. O código-fonte está em CoopHotkey.c.

L3 + X (botão X do controle PS4, equivalente a A no XInput) alterna o modo de parceiro IA, assim como F10. Esse atalho ainda precisa de teste físico no jogo.

## Arquivos e dependências

RE6.CoopHotkey.asi é o módulo atual, acompanhado de CoopHotkey.c. Ele usa bibliotecas do Windows e xinput1_3.dll para os atalhos do controle. Precisa de um loader ASI compatível já instalado, como o usado nesta instalação. Os pilotos anteriores de movimento e combate, suas DLLs, fontes e dependência MinHook estão em versoes-anteriores para referência. Eles não são necessários para o módulo atual e têm outro fluxo de inicialização.

P1 usa F6 para o modo IA e F7 para alternar parceiros com a câmera superior. Com dois controles nos slots XInput 0 e 1, cada jogador usa L3 + X (PS4) e L3 + R3 no próprio controle. Com um controle, ele pertence ao P2 e o P1 usa o teclado. Implementação do P1 compilada, teste na campanha pendente.
Em single player, F6 alterna o modo IA do protagonista e F7 alterna entre ele e os parceiros elegíveis com a câmera principal. Um único controle XInput pertence ao P1 nessa modalidade. Validação física em campanha solo pendente.
L3 + círculo (B no XInput) entrega o personagem selecionado à IA usando os estados do parceiro. Repita o atalho para restaurar o controle. F6 (P1) ou F10 (P2) também permitem sair dessa delegação. O movimento autônomo do protagonista e a preservação das propriedades de jogador normal ainda precisam de validação em campanha.
