# Modo Old 3DS para o FourthTube: projeto curto

## Objetivo
Fork do FourthTube que rode no Old 3DS/2DS sem travar nem desligar o console,
com a melhor imagem que ele aguentar. Não há garantia de zero travamentos.

## Decidido pelo usuário
- Foco no Old 3DS; o máximo de funções que couber sem travar.
- Tudo roda no console, sem PC (caminho 1).

## Caminhos considerados
1. Tudo no 3DS (ESCOLHIDO): sem dependência externa; 240p pode engasgar.
2. 3DS + PC convertendo o vídeo: mais leve no console; PC ligado, mais trabalho.

## Etapas (cada uma gera um .cia testado no console antes da próxima)
0. Base: fork compila sem mudanças no GitHub Actions. App com nome e UNIQUE_ID
   próprios (o original usa 0xBF74D) e pasta própria no SD, para conviver com o
   original. Atualizador aponta para o fork (hoje: erievs/FourthTube).
1. Medição: registrar no SD memória comum e linear livres, etapa e último erro.
   Não usar Menu_check_free_ram com frequência: ela aloca toda a RAM para medir.
2. Estabilidade (só quando !var_is_new3ds): telas criadas no primeiro uso;
   cache de miniaturas abaixo dos 300 atuais; limite de comentários/sugestões;
   conferir toda alocação que pode falhar.
   Reserva mínima de memória: abaixo dela, limpar caches, depois 144p, depois
   só áudio, depois parar o vídeo com aviso. Limiares saem da etapa 1.
3. Fluidez: 144p padrão, 240p opcional; baixar sozinho se atrasar; pausar
   miniaturas e tarefas de fundo durante o vídeo.
4. Extras, um por vez, mantidos só se passarem no teste.
   Ordem: modo só áudio com tela apagada, fila de vídeos, favoritos.

## Fora do escopo
360p+ no Old 3DS, download de vídeos, servidor no PC, mudanças no New 3DS.

## Plano B
Se 64 MB não bastarem, avaliar SystemMode maior (80/96 MB) no app.rsf.
Custo: abrir e fechar o app fica mais lento e o menu HOME é afetado.

## Teste de aceitação (no console do usuário)
1 h de uso sem travar: 10 vídeos seguidos, um de 30+ min, busca, comentários,
trocar de tela durante o vídeo, fechar/abrir a tampa, ir ao HOME e voltar.

## Licença
GPL-3.0: código aberto e créditos do FourthTube/ThirdTube mantidos.

## Ajustes na versao 0.1
- Telas sob demanda: adiado. Vazias, parecem pesar pouco; o gasto visto no codigo
  estava nos caches sem limite, no buffer de rede e nas texturas do video.
- Miniaturas carregam devagar durante o video, em vez de pausar.
- Limiares de memoria (5 / 2,5 / 1 MB) sao chutes iniciais, a calibrar com o diag.txt.
- Extras: ainda nao feitos.
