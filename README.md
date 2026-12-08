# Vinyl Pod: como eu montei um controle de Spotify em forma de toca-discos com ESP32

Fala, galera! Aqui é o **Tiago Moreira**, o **@tiudiy** no [Instagram](https://www.instagram.com/tiudiy), no [YouTube](https://www.youtube.com/@tiudiy) e no [TikTok](https://www.tiktok.com/@tiudiy). Hoje eu vou mostrar, passo a passo, como eu montei o **Vinyl Pod**: um mini toca-discos que controla o Spotify, com um disco de vinil girando numa tela redonda, a roda de um iPod feita com um motor velho de HD e três botões de toque escondidos na tampa.

Eu escrevi este guia pensando em quem nunca montou nada. Tem a lista de compras, todas as ligações desenhadas, os códigos prontos e um roteiro de testes. E o melhor: você não precisa mexer em uma linha de código para configurar. O aparelho cria uma rede Wi-Fi própria, você lê um QR code com o celular e configura tudo por uma página.

## O que é o Vinyl Pod

A ideia nasceu de duas plaquinhas ESP32 com tela que estavam paradas aqui na bancada. Uma tem tela redonda, e na hora eu pensei: isso aqui tem cara de disco de vinil. A outra é retangular, perfeita para ser o visor. Juntei com um motor de HD que eu tinha tirado de um computador velho, umas baterias 18650 e uns botões touch, e o resultado é esse:

- **Tela redonda (1,28"):** mostra um disco de vinil girando com a capa do álbum no meio e um anel de progresso na borda. Quando você pausa, o disco para. Ela não tem toque: só mostra, e o botão de menu troca o que aparece nela.
- **Tela retangular (1,9"):** é o cérebro. Conecta no Wi-Fi, conversa com o Spotify e mostra tudo o que a capa não mostra: nome da música, artista, álbum, em qual aparelho está tocando, volume, tempo e a próxima da fila.
- **Motor de HD como roda:** você gira o prato com o dedo, como a roda de um iPod. Muda volume, troca de música, ajusta o timer, o brilho e até o tema, dependendo da página aberta.
- **OLED de 0,91":** uma barrinha de status com hora, Wi-Fi, bateria e a página do menu. Enquanto você gira a roda, ela vira uma barra com o valor.
- **Três botões touch:** A toca e pausa, B pula de música e C troca a página do menu.
- **Baterias com recarga por USB-C:** funciona sem fio nenhum.

**Uma coisa importante antes de começar:** o som não sai do aparelho. O Spotify não deixa placas caseiras tocarem as músicas, então o Vinyl Pod é um controle remoto inteligente. A música continua tocando no celular, no computador ou na caixa de som onde o Spotify está aberto, e ele comanda e mostra tudo. E precisa de **Spotify Premium**, porque o Spotify só libera os comandos de tocar, pausar e pular para contas Premium.

![Como as peças conversam](docs/imagens/01_como_as_pecas_conversam.png)

Só a placa retangular fala com a internet. Ela manda para a redonda, sem fio, tudo o que a redonda precisa: a página do menu, a hora certa, o tema e até a imagem da capa. Por isso a tela redonda não tem nenhuma configuração: você liga e ela funciona.

Todos os códigos estão neste repositório:

| Pasta | O que é |
| --- | --- |
| `vinylpod_principal/` | Placa retangular (ESP32-S3): Wi-Fi, Spotify, tela grande, OLED, botões e roda |
| `vinylpod_disco/` | Placa redonda (ESP32-C3): o disco girando e as páginas do menu |
| `pegar_token_spotify.py` | Opcional: pega o refresh token do Spotify pelo computador |
| `docs/imagens/` | Desenhos e telas usados neste guia |

## As peças que eu usei

Estas são as peças da minha bancada. Os modelos estão impressos nas placas; confira o nome no verso da sua antes de ligar qualquer fio.

| Peça | O que é | Papel no projeto |
| --- | --- | --- |
| Placa retangular preta com logo "W" | Waveshare ESP32-S3-LCD-1.9: ESP32-S3 com 8 MB de PSRAM, 16 MB de flash, tela de 1,9" (170×320, chip ST7789), conector de bateria e carregador embutido | Cérebro: Wi-Fi, Spotify, visor, OLED, botões e roda |
| Placa redonda amarela "ESP32-2424S012" | ESP32-C3 com tela redonda de 1,28" (240×240, chip GC9A01), versão sem toque | O disco girando e as páginas do menu |
| Plaquinha azul "0.91 OLED" | Tela OLED 128×32, chip SSD1306, ligada por I2C (2 fios de dados) | Barra de status |
| Botões "TOUCH" vermelhos (3) | Sensor de toque TTP223: o pino I/O vai para 3,3 V quando você encosta o dedo | Botões A, B e C |
| Plaquinha azul com USB-C "4056" (HW-373) | Carregador de bateria de lítio TP4056 com proteção | Carregar e proteger as baterias |
| 2 baterias 18650 | Células de lítio de 3,7 V | Energia, ligadas em paralelo |
| Motor do prato de um HD | 3 bobinas + 1 fio comum, com ímãs no prato | A roda de girar (funciona como gerador) |

As duas placas ESP32 já vêm com a tela soldada, então não tem fio nenhum nas telas grandes. Os acessórios ligam todos na placa retangular, e a redonda conversa com ela sem fio, por **ESP-NOW**.

### O que mais você vai precisar

Os preços são aproximados, de lojas brasileiras e do AliExpress.

| Item | Para que serve | Qtd. | Preço aprox. |
| --- | --- | --- | --- |
| Botão touch TTP223 | O terceiro botão, se você tiver só dois | 1 | R$ 3 a 5 |
| Resistores de 1 kΩ (marrom, preto, vermelho) | Protegem os pinos da placa nos fios do motor | 2 | R$ 1 (pacote) |
| Resistores de 10 kΩ (marrom, preto, laranja) | Criam o "meio" de 1,65 V onde o sinal do motor oscila | 2 | R$ 1 (pacote) |
| Capacitor cerâmico de 100 nF ("104") | Opcional: deixa o meio de 1,65 V mais estável | 1 | R$ 1 |
| Chave liga/desliga (SS12D00 ou gangorra pequena) | Desligar tudo sem tirar a bateria | 1 | R$ 2 a 5 |
| Suporte para 2 baterias 18650 | Nunca solde direto na pilha: o calor estraga a célula | 1 | R$ 8 a 15 |
| Cabo de bateria de 2 pinos (MX1.25 / JST 1,25 mm) | Levar a bateria às duas placas | 2 | R$ 5 a 10 |
| Placa perfurada pequena | Soldar os resistores e emendar 3,3 V e GND | 1 | R$ 5 a 10 |
| Fios finos (26 AWG), solda e termorretrátil | Ligações | – | R$ 20 a 40 |
| Multímetro | Medir tensões e achar o fio comum do motor | 1 | R$ 30 a 60 |
| Caixa (impressão 3D, MDF ou acrílico) | O corpo do aparelho | 1 | varia |
| Amplificador LM358 | Só se a roda ficar fraca demais (explico lá embaixo) | 0 ou 1 | R$ 3 |

Ferramentas: ferro de solda de 30 a 60 W, alicate de corte e fita dupla face ou cola quente.

## Passo 1: a energia

Eu comecei pela energia, porque é a parte que pede mais cuidado. As duas baterias ficam em paralelo, passam pelo carregador TP4056 e por uma chave, e daí alimentam as duas placas. Em paralelo, as duas 18650 continuam com 3,7 V, mas duram o dobro. O motor de HD não recebe energia nenhuma: ele só gera sinal quando você gira.

![Caminho da energia](docs/imagens/02_energia.png)

As duas placas ESP32 já têm regulador e uma entrada para bateria de 3,7 V (aquele conector branco pequeno), então não precisa de conversor. O TP4056 carrega as baterias pelo USB-C dele e, pela saída OUT, corta tudo se a bateria ficar baixa demais ou se tiver um curto.

### Como eu liguei

1. Antes de juntar as baterias, meça cada uma com o multímetro. A diferença entre elas tem que ser de no máximo 0,1 V. Se uma estiver bem mais baixa, carregue ela sozinha no TP4056 antes, porque baterias com cargas diferentes descarregam uma na outra com corrente alta.
2. Coloque as duas no suporte em paralelo: positivo com positivo, negativo com negativo.
3. Ligue o positivo das baterias no **B+** do TP4056 e o negativo no **B−**.
4. Do **OUT+** do TP4056, passe por um lado da chave liga/desliga. O outro lado da chave vira a "linha positiva" do aparelho.
5. O **OUT−** vira a "linha negativa" (GND).
6. Da linha positiva e da negativa, saem dois cabos: um MX1.25 para o conector de bateria da placa retangular e um JST 1,25 mm de 2 pinos para o conector BAT da redonda. Se não tiver o cabo da redonda, dá para soldar dois fios finos direto nos terminais do conector, por trás da placa. Para testar na mesa, a redonda também funciona só num carregador de celular.
7. Antes de plugar nas placas, ligue a chave e meça a ponta de cada cabo: tem que dar entre 3,0 e 4,2 V, com o positivo no fio certo.

### Quanto dura a bateria

Com duas 18650 de uns 2.500 mAh, as duas telas acesas e o Wi-Fi ligado, dá umas **10 a 15 horas** de uso. Quer mais? Coloque mais células em paralelo, todas com a mesma carga. O TP4056 carrega com 1 A independente de quantas baterias tiver, então mais baterias demoram mais para encher: duas levam umas 5 horas do zero.

### Regras de segurança

- Para carregar, use só o USB-C do TP4056. As placas têm carregador próprio, e plugar o USB delas com a chave ligada põe dois carregadores trabalhando juntos.
- Para programar as placas pelo USB, desligue a chave primeiro.
- Isole todas as emendas com termorretrátil. Curto em bateria de lítio esquenta muito rápido.
- Se uma bateria estiver amassada, estufada ou abaixo de 2,5 V, descarte num ponto de coleta e use outra.

## Passo 2: as ligações

Todos os fios de dados vão na placa retangular. A redonda só recebe energia. Os números são os GPIO impressos ao lado de cada pino (o "16" é o GPIO16) e já estão no código.

**Regra de ouro:** todos os GND do projeto precisam estar ligados entre si.

![Esquema elétrico completo](docs/imagens/03_esquema_eletrico.png)

Os fios de 3,3 V e de GND dos acessórios se juntam numa linha comum que vai até os pinos 3V3 e GND da placa retangular. Eu emendei tudo numa barra de pinos na placa perfurada e levei um fio só de cada até a placa.

| De | Pino | Para (placa retangular) | Observação |
| --- | --- | --- | --- |
| OLED 0,91" | GND | GND | |
| OLED 0,91" | VCC | 3V3 | Nunca no 5 V nem na bateria |
| OLED 0,91" | SDA | GPIO1 | Dados |
| OLED 0,91" | SCL | GPIO2 | Relógio |
| Botão touch A | VCC / GND | 3V3 / GND | |
| Botão touch A | I/O | GPIO16 | Tocar e pausar |
| Botão touch B | VCC / GND | 3V3 / GND | |
| Botão touch B | I/O | GPIO21 | Próxima, anterior, curtir |
| Botão touch C | VCC / GND | 3V3 / GND | |
| Botão touch C | I/O | GPIO7 | Menu |
| Motor de HD | fase A | R1 (1 kΩ) → GPIO5 | O resistor fica no meio do fio |
| Motor de HD | fase B | R2 (1 kΩ) → GPIO6 | O resistor fica no meio do fio |
| Motor de HD | comum | ponto do meio entre R3 e R4 | |
| Motor de HD | fase C | não ligar | Isole com termorretrátil |
| R3 (10 kΩ) | uma ponta | 3V3 | A outra ponta vai no ponto do meio |
| R4 (10 kΩ) | uma ponta | GND | A outra ponta vai no ponto do meio |
| C1 (100 nF, opcional) | duas pernas | ponto do meio e GND | Sem polaridade |
| Placa redonda | nenhum fio de dados | – | Só energia, pelo conector BAT |

Detalhes que me pegaram (e podem pegar você):

- **Ordem dos pinos do OLED.** Algumas plaquinhas vêm GND-VCC-SCL-SDA e outras VCC-GND-SCL-SDA. Leia o que está impresso, não a posição.
- **Botões TTP223.** O pino do meio costuma ser o I/O. Eles se calibram quando ligam, então não encoste neles na hora de ligar o aparelho.
- **Pinos da placa retangular.** Se algum número não existir na sua placa, use outro pino livre, evitando 0, 3, 4, 8 a 15, 19, 20 e 43 a 46, que a placa usa por dentro, e troque no `config.h`.

## Passo 3: o motor de HD vira a roda do iPod

Essa é a parte mais legal do projeto. O motor não recebe energia: quando você gira o prato com o dedo, ele gera um sinal pequeno, e a placa lê para que lado e quanto você girou.

### Como funciona

- Dentro do motor tem três bobinas e um anel de ímãs no prato. Quando o prato gira, os ímãs passam pelas bobinas e geram tensão, como o dínamo de uma bicicleta: dezenas de milivolts girando devagar, centenas girando rápido.
- As três fases geram ondas desencontradas. Lendo duas delas, o código calcula o ângulo do prato e sabe o lado do giro. A cada pedaço de giro ele conta um "clique", como a rodinha do mouse.
- A onda vai para o positivo e para o negativo, mas o ESP32 só lê de 0 a 3,3 V. Por isso o fio comum do motor vai num "ponto do meio" de 1,65 V, feito com dois resistores iguais (R3 e R4). A onda sobe e desce em volta de 1,65 V, sempre dentro do que a placa lê.
- R1 e R2 protegem os pinos se você girar o prato muito rápido.

### Achando os fios do motor

O motor tem 4 pinos: 3 fases e o comum.

1. Coloque o multímetro na menor escala de resistência (200 Ω).
2. Meça todos os pares de pinos (são 6) e anote.
3. Um dos pinos dá metade do valor contra qualquer outro (por exemplo 1,2 Ω em vez de 2,4 Ω). Esse é o comum.
4. Dos outros três, escolha dois para serem a fase A e a fase B. O terceiro fica isolado.

Os pinos são fininhos: solde os fios com calma e isole com termorretrátil.

### Montando o circuitinho

1. Solde R3 e R4 em série. A junção dos dois é o ponto do meio.
2. Ligue a ponta livre de R3 no 3V3 e a ponta livre de R4 no GND.
3. Ligue o comum do motor no ponto do meio. Se for usar o C1, solde entre o ponto do meio e o GND.
4. Fase A → R1 → GPIO5. Fase B → R2 → GPIO6.
5. Com a placa ligada e o prato parado, meça o ponto do meio: tem que dar perto de 1,65 V.

Para ficar gostoso de girar, eu colei no prato um disco de acrílico com a borda emborrachada. Uma tampa ou uma peça impressa em 3D com borda serrilhada também fica ótima.

Os ajustes da roda (sensibilidade, graus por clique, sentido, volume por clique) ficam na página de configuração pelo celular, com a força do sinal aparecendo ao vivo enquanto você gira. Explico mais lá embaixo.

## Passo 4: gravar os programas nas placas

As duas placas são programadas pela Arduino IDE, pelo cabo USB-C, uma de cada vez. Você não precisa alterar nada nos códigos: Wi-Fi, Spotify e ajustes se configuram depois, pelo celular.

### Preparando a Arduino IDE

1. Baixe a Arduino IDE 2 em arduino.cc/en/software e instale.
2. Em **Arquivo > Preferências**, no campo "URLs adicionais para Gerenciadores de Placas", cole: `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
3. Em **Ferramentas > Placa > Gerenciador de Placas**, procure **esp32** (Espressif Systems) e instale a versão 3.x mais nova.
4. Em **Ferramentas > Gerenciar Bibliotecas**, instale **LovyanGFX** (lovyan03), **ArduinoJson** versão 7 (Benoit Blanchon) e **U8g2** (oliver).

### Placa retangular (o cérebro)

1. Desligue a chave da bateria e ligue a placa no computador pelo USB-C.
2. Baixe este repositório (botão **Code > Download ZIP**) e abra `vinylpod_principal/vinylpod_principal.ino`.
3. Em **Ferramentas**, escolha: Placa **ESP32S3 Dev Module**, USB CDC On Boot **Enabled**, Flash Size **16MB**, PSRAM **OPI PSRAM**, Partition Scheme **16M Flash (3MB APP/9.9MB FATFS)** e a porta que apareceu.
4. Clique em **Carregar**. Na primeira vez leva 1 a 2 minutos.
5. Quando terminar, a tela mostra um QR code. Pronto, a placa está esperando a configuração.

### Placa redonda (o disco)

1. Ligue a placa redonda pelo USB-C dela.
2. Abra `vinylpod_disco/vinylpod_disco.ino`. Não tem nada para preencher.
3. Em **Ferramentas**: Placa **ESP32C3 Dev Module**, USB CDC On Boot **Enabled**, Flash Size **4MB**, Partition Scheme **Default 4MB with spiffs**.
4. Clique em **Carregar**.

Se a placa não aparecer nas portas ou der "No serial data received", segure **BOOT**, aperte e solte **RESET** e solte o BOOT. Ela entra em modo de gravação; tente de novo.

**Um aviso honesto:** eu escrevi os códigos a partir das fichas técnicas das placas, mas eles ainda não foram compilados nem testados nas placas reais. Se aparecer algum erro, me chama nas redes que a gente resolve.

## Passo 5: configurar tudo pelo celular

Aqui está a parte que eu mais caprichei. Ninguém precisa mexer no código: na primeira vez que liga, o aparelho cria uma rede Wi-Fi própria e mostra um QR code. Você lê com a câmera, escolhe o Wi-Fi de casa e conecta o Spotify, tudo por uma página que a própria placa mostra.

![Configuração pelo celular em 4 passos](docs/imagens/04_configuracao_4_passos.png)

### 1. Entrar no Wi-Fi do aparelho

1. Ligue o aparelho. A tela retangular mostra um QR code com o nome da rede (**VinylPod-** e mais quatro letras) e a senha. A tela redonda e o OLED mostram os mesmos dados.
2. Aponte a câmera para o QR e toque em **Conectar**. Se não ler, entre na rede pelo menu de Wi-Fi do celular e digite a senha que aparece na tela.
3. A página de configuração abre sozinha, igual Wi-Fi de hotel. Se não abrir, a tela troca para um segundo QR: leia ele ou abra **192.168.4.1** no navegador.
4. No passo 1 da página, toque em **Procurar redes**, escolha a rede da sua casa, digite a senha e toque em **Salvar e conectar**. Use uma rede de 2,4 GHz: o ESP32 não enxerga 5 GHz.
5. O aparelho reinicia e entra na sua rede. Volte o celular para o Wi-Fi de casa.

![Página de configuração no modo Wi-Fi, com a lista de redes](docs/imagens/05_pagina_wifi.png)

Se a senha estiver errada ou a rede sumir, o aparelho volta sozinho para o modo de configuração. Para trocar de rede depois, segure o botão **C por 5 segundos**.

### 2. Criar o app do Spotify

Para controlar o Spotify, você precisa de um "app" gratuito no site de desenvolvedores. Desde fevereiro de 2026, o Spotify exige que o dono desse app tenha Premium.

1. Entre em developer.spotify.com/dashboard com a sua conta e aceite os termos.
2. Clique em **Create app** e preencha: App name **Vinyl Pod**, App description **Controle de música caseiro**, Redirect URIs `http://127.0.0.1:8888/callback` (exatamente assim, depois clique em **Add**).
3. Em "Which API/SDKs are you planning to use?", marque **Web API**. Aceite os termos e clique em **Save**.
4. Abra o app, vá em **Settings** e copie o **Client ID**. Clique em **View client secret** e copie o **Client secret**.

O Client secret é como uma senha: não publique e não mande para ninguém.

### 3. Conectar o Spotify

Agora a tela mostra **FALTA O SPOTIFY** com outro QR code.

1. Leia o QR, ou abra **http://vinylpod.local** no navegador. Em alguns Android o .local não funciona; use o número que aparece na tela (algo como 192.168.0.23).
2. No passo 2 da página, cole o Client ID e o Client secret e toque em **Salvar e entrar no Spotify**.
3. Abre o login do Spotify. Entre e toque em **Concordo**.
4. O navegador vai para uma página que não carrega, com endereço começando por **127.0.0.1**. É normal! O Spotify só aceita esse tipo de endereço para aparelhos caseiros, e o código de que o Vinyl Pod precisa está dentro dele. Copie o endereço inteiro da barra.
5. Volte para a página do Vinyl Pod, cole no campo **Endereço copiado** e toque em **Concluir**. Em poucos segundos a tela mostra a música que está tocando.

![Página de configuração já na sua rede, com o passo do Spotify aberto](docs/imagens/06_pagina_spotify.png)

O aparelho pede permissão para ler o que está tocando, controlar a reprodução e curtir músicas. A chave fica guardada na placa e vale até você tirar o acesso nas configurações da sua conta do Spotify.

### A página continua lá depois

A página fica sempre em **http://vinylpod.local**. Nela dá para:

- trocar o tema;
- ajustar a roda vendo a força do sinal ao vivo;
- calibrar a bateria digitando o valor que o multímetro mostra;
- trocar o fuso horário;
- parear a tela redonda de novo, se trocar uma das placas;
- atualizar o programa mandando um arquivo .bin, sem cabo;
- reiniciar ou apagar tudo e voltar ao modo de fábrica.

O Client secret e as senhas ficam só na placa: a página nunca mostra eles de volta. Mas qualquer pessoa na sua rede consegue abrir a página, então não use o aparelho em rede pública.

**Para quem programa:** o script `pegar_token_spotify.py` (está neste repositório) faz o login pelo computador e mostra o refresh token, que você cola em "Avançado" na página. Também dá para preencher Wi-Fi e Spotify direto no `config.h`.

## Passo 6: testar antes de fechar a caixa

Teste cada parte separada, na mesa e pelo USB, antes de montar na caixa. Se algo não funcionar, você sabe exatamente onde está o problema. Essa é a ordem que eu segui:

1. **Placa retangular sozinha:** grave o código, siga o Passo 5 e veja a música do seu Spotify aparecer.
2. **Botões:** com música tocando, ligue os três. A pausa e toca; B pula; C troca a página e aparece "MENU: ..." no rodapé da tela retangular.
3. **OLED:** ligue os 4 fios. Aparecem a hora, o Wi-Fi, a bateria e "MENU:VINIL" (sem bateria a % fica errada, normal).
4. **Roda:** monte os resistores e ligue o motor. Na página do celular, em Ajustes, a "Força agora" fica abaixo da sensibilidade com o prato parado e sobe quando você gira. Depois teste o volume girando na página Vinil.
5. **Placa redonda sozinha:** grave o código. Sem a principal ligada, ela mostra "procurando a placa principal...".
6. **As duas juntas, sem fio:** deixe as duas ligadas, sem fio nenhum entre elas. Em poucos segundos o disco mostra a capa e gira quando a música toca. Aperte C e confira as 7 páginas.
7. **Energia:** monte baterias, TP4056, chave e cabos. Tire os USBs e ligue a chave: as duas placas devem funcionar pela bateria.

## Passo 7: a caixa

Eu pensei num mini toca-discos de uns 12 × 9 × 4 cm:

- **Tampa:** a tela redonda no centro, como o disco; o motor de HD num canto, com o prato aparecendo por um furo; a tela retangular na frente, deitada, como um visor; o OLED numa faixa no topo.
- **Botões touch:** colados por dentro da tampa, em fila: A, B e C. O TTP223 funciona através de 2 a 3 mm de plástico, acrílico ou MDF, então os botões ficam invisíveis. Marque o lugar com um adesivo ou uma gravação.
- **Embaixo:** baterias, TP4056 com o USB-C virado para um furo e a plaquinha da roda.
- **Lateral:** a chave e o furo do USB-C de carga. Deixe acesso ao USB-C das placas para reprogramar sem desmontar.

![Layout da caixa, vista de cima e de lado](docs/imagens/07_caixa.png)

Prenda as placas com parafusos M2 ou fita dupla face grossa, e os fios com cola quente. Se for imprimir em 3D, meça as placas com paquímetro antes de desenhar.

## Como usar: todas as telas

### Os três botões

| Botão | Toque rápido | Dois toques | Segurar |
| --- | --- | --- | --- |
| A (play) | Pausa ou volta a tocar | – | Modo noite: apaga as telas. Qualquer botão acende de novo |
| B (próxima) | Próxima música | Música anterior | Curte a música e mostra um coração na tela redonda |
| C (menu) | Próxima página da tela redonda | – | Volta direto para o Vinil. Segurando 5 segundos, abre o modo de configuração |

### A tela redonda

A tela redonda tem 7 páginas, que você troca com o botão C. A roda muda de função conforme a página aberta. Ela também tem telas especiais para quando nada está tocando, para a configuração e para quando está procurando a placa principal.

![Todas as telas da tela redonda](docs/imagens/08_telas_redonda.png)

| Página | O que mostra | O que a roda faz |
| --- | --- | --- |
| 1. Vinil | O disco girando com a capa e o anel de progresso; para quando pausa | Volume (2% por clique) |
| 2. Volume | Um mostrador grande com o volume | Volume |
| 3. A seguir | A próxima música da fila e o artista | Pula ou volta música a cada 4 cliques |
| 4. Relógio | Relógio de ponteiros, acertado pela internet | Brilho das telas |
| 5. Timer | Quantos minutos faltam para pausar sozinho | +5 ou −5 minutos, até 2 horas |
| 6. Modos | Aleatório e repetição | Direita liga o aleatório; esquerda troca a repetição |
| 7. Sistema | Bateria, sinal do Wi-Fi, o tema e em qual aparelho está tocando | Troca o tema |

O volume só vai para o Spotify quando você para de girar, para não encher o Spotify de pedidos. Quando o timer chega a zero, a música pausa sozinha.

### A tela retangular e o OLED

Na primeira versão, a tela retangular mostrava a capa do álbum de novo. Só que a capa já está girando no disco, então eu repensei: a tela retangular virou o painel de informações, aquilo que você lê de relance.

- **No topo:** uma faixa fina na cor da capa (o código calcula a cor média da imagem), "TOCANDO EM" com o nome do aparelho onde o Spotify está e etiquetas de ALEAT, REP e VOL.
- **No meio:** o nome da música em letra grande (quebra em duas linhas se for comprido), o artista na cor de destaque do tema e o álbum embaixo.
- **A barra de tempo:** no estilo do tema, com o tempo que passou e quanto falta.
- **No rodapé:** a próxima música da fila ("A SEGUIR"). Quando você aperta C, mostra a página aberta ("MENU: TIMER"); avisos como "Curtida!" aparecem em laranja por 2 segundos; e o timer fica no canto direito.

O OLED é a barra de status: hora, Wi-Fi, bateria e a página do menu (esse é o visual do tema Escuro; cada tema tem o seu, mais abaixo). Enquanto você gira a roda, ele vira uma barra com o valor que está mudando.

![Estados da tela retangular e do OLED](docs/imagens/09_tela_retangular_oled.png)

### Os 5 temas

São 5 temas. Cada um muda as cores, as letras, o objeto que gira na tela redonda e a disposição da tela retangular. Para trocar, abra a página Sistema na tela redonda e gire a roda, ou escolha na página do celular, em Ajustes. O tema fica salvo mesmo desligando.

![Os 5 temas nas duas telas](docs/imagens/10_temas.png)

| Tema | Tela redonda | Tela retangular |
| --- | --- | --- |
| Escuro | Vinil preto com selo vermelho e anel verde | Fundo preto, faixa na cor da capa, barra fina verde |
| Claro | CD prateado com reflexos de arco-íris e furo grande | Fundo claro com detalhes azuis |
| Vintage | Vinil sépia com o braço da agulha por cima, letras com serifa | Moldura dupla, tons de papel antigo, letras com serifa |
| Divertido | Vinil rosa sobre roxo com detalhes amarelos | Cantos redondos, cores fortes e barra grossa |
| High-tech | Anéis neon girando em volta da capa parada, números digitais | Cantoneiras de mira, letras digitais e barra em blocos |

### O OLED em cada tema

O OLED só acende numa cor, mas isso não quer dizer que ele precisa ser sempre igual. Então eu fiz um layout diferente para cada tema, mudando a forma de mostrar as informações e não só a letra. Ele troca junto com o tema, e a tela de girar a roda e a de configuração também seguem o estilo de cada um.

![O OLED nos 5 temas: tocando, girando a roda e pausado com timer](docs/imagens/11_oled_temas.png)

| Tema | Estilo | O que aparece |
| --- | --- | --- |
| Escuro | Clássico | Hora grande, barrinhas do Wi-Fi, bateria e a página do menu. Girando a roda, uma barra com o valor |
| Claro | Invertido | A tela toda acesa com as letras apagadas: hora, dia da semana, data, se o Wi-Fi está bom, bateria e um ícone de play ou pause |
| Vintage | Rádio antigo | Moldura arredondada, hora com serifa, o nome da música passando como letreiro e um dial de rádio cuja agulha anda com a música. Girando a roda, a agulha mostra o volume |
| Divertido | Animado | Um equalizador que dança enquanto toca, uma carinha que sorri e dorme quando você pausa, a hora num balão e a música rolando embaixo. Girando a roda, uma pílula de cantos redondos |
| High-tech | HUD | Cantoneiras de mira, hora grande, bateria em número, sinal do Wi-Fi em dBm, a página entre colchetes e o progresso da música em 30 blocos |

Para as animações ficarem lisinhas, o OLED agora redesenha umas 8 vezes por segundo, separado da tela grande. Quando o timer está ligado, os minutos que faltam aparecem em todos os temas.

### Ideias para personalizar

- **Timer para dormir:** abra a página Timer, gire até 30 minutos e volte para o Vinil. Quando zerar, a música pausa.
- **Modo noite:** segure A para apagar as telas sem parar a música.
- **Trocar o que cada botão faz:** as ações ficam na função `trataBotoes()` do código principal.
- **Velocidade do disco:** em `vinylpod_disco/config.h`, mude `ROTACOES_POR_MINUTO` de 33,3 para 45.

## Problemas comuns

A maioria dos problemas é Wi-Fi, um fio trocado ou um endereço do Spotify colado errado. Abra o Monitor Serial (115200) da placa retangular: as mensagens dizem o que deu errado.

| Sintoma | Causa provável | Solução |
| --- | --- | --- |
| "Wi-Fi falhou" na tela | Rede de 5 GHz, nome ou senha errados | O aparelho volta para a configuração. Escolha uma rede de 2,4 GHz e confira a senha |
| Erro do Spotify na página | Client ID ou secret errado, Redirect URI diferente, ou endereço colado pela metade | A mensagem diz qual é. Cada endereço copiado só vale uma vez: entre de novo |
| "Abra o Spotify no celular" | Nenhum aparelho com Spotify ativo | Abra o Spotify e toque uma música uma vez |
| "Spotify recusou o comando" | Conta sem Premium | Confirme o Premium |
| Volume não muda | Alguns celulares não deixam mudar o volume pela internet | No computador e em caixas Spotify Connect costuma funcionar |
| Tela retangular branca ou com cores trocadas | Placa diferente da esperada | Confira o modelo. Se as cores estiverem invertidas, troque `p.invert = true` para `false` |
| Imagem deslocada na tela retangular | Margem | Mude `p.offset_x = 35` para 0 ou 52 |
| Disco não mostra a capa | A redonda ainda não achou a principal, ou pareou com outra | Espere uns 20 segundos. Se continuar "procurando", toque em Parear a tela redonda na página |
| OLED apagado | VCC/GND invertidos ou SDA/SCL trocados | Confira a marcação dos pinos |
| Botão dispara sozinho | O TTP223 calibrou com o dedo encostado, ou fio longo e solto | Desligue e ligue sem tocar nos botões; encurte os fios |
| Bateria em % errada | Divisor de tensão diferente | Meça com o multímetro e digite o valor em Ajustes |
| Roda não responde | Ponto do meio sem 1,65 V, fio solto ou sinal fraco | Meça o ponto do meio; diminua a sensibilidade na página |
| Roda "gira sozinha" | Ruído, sensibilidade baixa demais | Aumente a sensibilidade, encurte os fios e coloque o C1 |
| Roda ao contrário | Fases A e B trocadas | Na página, mude Sentido do giro para Invertido |
| Roda só responde girando rápido | Sinal fraco do motor | Diminua a sensibilidade ou use o amplificador LM358 |
| Não acho o endereço da página | O celular não entende vinylpod.local | Veja o número na página Sistema da tela redonda, ou segure C por 5 s |

Não ligue o motor de HD na bateria nem em nenhum pino de alimentação: ele só vai nos resistores, como no esquema.

## Bora montar o seu?

É isso, galera! Se você montar o seu Vinyl Pod, me marca que eu quero muito ver: **@tiudiy** no [Instagram](https://www.instagram.com/tiudiy), no [YouTube](https://www.youtube.com/@tiudiy) e no [TikTok](https://www.tiktok.com/@tiudiy). Travou em algum passo? Me manda uma foto da ligação e o que aparece no Monitor Serial que eu te ajudo. Valeu, e até o próximo projeto!

**Tiago Moreira**
