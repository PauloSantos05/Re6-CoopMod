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
`nL3 + X (botão X do controle PS4, equivalente a A no XInput) alterna o modo de parceiro IA, assim como F10. Esse atalho ainda precisa de teste físico no jogo.
