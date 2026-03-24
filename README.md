# ESP32-S3 ST7796 I8080 + FT6336U + LVGL

Projeto completo em `ESP-IDF` para `ESP32-S3` com:

- display `ST7796`
- barramento paralelo `Intel 8080` de 8 bits
- touch capacitivo `FT6336U`
- interface gráfica com `LVGL 9`
- arquitetura modular em `.c` e `.h`

O objetivo deste repositório é servir como base real para aplicações HMI embarcadas, com separação clara entre bootstrap, driver de display, driver de touch e camada gráfica.

## Visão Geral

Este projeto usa o periférico oficial de LCD paralelo da Espressif por meio do módulo `esp_lcd`, em vez de implementar o barramento manualmente por GPIO. Com isso, o `ST7796` opera no modo `I8080 8-bit` com envio de comandos por polling e envio de pixels por DMA.

O touch `FT6336U` foi integrado via `I2C` com driver próprio e também foi conectado ao `LVGL` como dispositivo de entrada do tipo `pointer`.

A aplicação foi organizada em camadas:

1. `main.c`: bootstrap mínimo da placa
2. `st7796.c/.h`: driver do display
3. `ft6336u.c/.h`: driver do touch
4. `lvgl_app.c/.h`: integração do LVGL e demo visual
5. `st7796_port.h`: configuração centralizada de hardware e comportamento

## Principais Recursos

- Driver completo do `ST7796` em módulos separados
- Driver completo do `FT6336U` em módulos separados
- Uso do `esp_lcd` com barramento `I80`
- Comandos curtos enviados por polling
- Frames RGB565 enviados por DMA
- Buffer parcial para reduzir consumo de RAM interna
- `LVGL 9` integrado por `idf_component.yml`
- Touch integrado ao `LVGL`
- Reset compartilhado entre LCD e touch tratado na configuração
- Comentários Doxygen nos `.h` e `.c`

## Arquitetura do Projeto

```text
.
├── CMakeLists.txt
├── README.md
├── sdkconfig
├── sdkconfig.old
├── main
│   ├── CMakeLists.txt
│   ├── idf_component.yml
│   ├── main.c
│   ├── st7796.h
│   ├── st7796.c
│   ├── ft6336u.h
│   ├── ft6336u.c
│   ├── lvgl_app.h
│   ├── lvgl_app.c
│   └── st7796_port.h
└── build
```

### Responsabilidade de cada arquivo

- `main/main.c`
  Inicializa o LCD, inicializa o touch e entrega ambos para a camada gráfica.
- `main/st7796.h`
  Define a API pública do driver do display.
- `main/st7796.c`
  Implementa o driver do `ST7796` usando `esp_lcd` e `I8080 8-bit`.
- `main/ft6336u.h`
  Define a API pública do driver do touch.
- `main/ft6336u.c`
  Implementa o `FT6336U` via `I2C`.
- `main/lvgl_app.h`
  Define a API pública da integração com o `LVGL`.
- `main/lvgl_app.c`
  Contém o runtime do `LVGL`: tick, flush, input device, buffers, task e demo.
- `main/st7796_port.h`
  Centraliza todos os `#define` de hardware e ajustes do projeto.
- `main/idf_component.yml`
  Declara a dependência externa do `LVGL`.

## Tecnologias Utilizadas

- `ESP32-S3`
- `ESP-IDF 5.5.x`
- `esp_lcd`
- `LVGL 9.5.0`
- `ST7796`
- `FT6336U`
- `I8080 8-bit`
- `I2C`

## Dependência do LVGL

O `LVGL` é obtido via `ESP-IDF Component Manager`.

Arquivo:

- `main/idf_component.yml`

Dependência atual:

```yaml
dependencies:
  lvgl/lvgl:
    version: "==9.5.0"
```

## Fluxo de Execução do Projeto

O fluxo completo da aplicação foi simplificado para deixar o `main.c` limpo e previsível.

### 1. `app_main()`

O ponto de entrada faz três coisas:

1. verifica se os pinos obrigatórios do barramento foram preenchidos
2. inicializa o driver do LCD
3. inicializa o driver do touch
4. inicia a camada do `LVGL`

Em outras palavras, o `main.c` não contém lógica de interface, callbacks de flush, task gráfica ou leitura direta do touch.

### 2. Inicialização do display

A função `app_init_lcd()`:

- calcula o tamanho do buffer parcial
- monta um `st7796_config_t`
- cria o driver com `st7796_new()`
- executa `st7796_reset()`
- executa `st7796_init()`
- liga o painel com `st7796_set_display_on()`
- liga o backlight com `st7796_set_backlight()`, quando disponível

### 3. Inicialização do touch

A função `app_init_touch()`:

- monta um `ft6336u_config_t`
- cria a instância com `ft6336u_new()`
- inicializa o controlador com `ft6336u_init()`

### 4. Subida do LVGL

A função `lvgl_app_start(lcd, touch)`:

- guarda os handles de hardware
- inicializa o runtime do `LVGL`
- cria buffers de renderização em RAM compatível com DMA
- cria o display do `LVGL`
- registra o callback de flush
- registra o input device do touch
- cria o timer periódico de tick
- cria a task dedicada do `LVGL`

## Driver do Display ST7796

O driver do `ST7796` foi implementado para trabalhar com o barramento paralelo oficial do `ESP-IDF`, evitando bit-banging manual.

### Periférico e APIs utilizadas

O módulo usa principalmente:

- `esp_lcd_new_i80_bus()`
- `esp_lcd_new_panel_io_i80()`
- `esp_lcd_panel_io_tx_param()`
- `esp_lcd_panel_io_tx_color()`
- `esp_lcd_i80_alloc_draw_buffer()`

### O que o driver faz

- cria o barramento `I80`
- configura os sinais do painel
- controla reset por hardware ou software
- controla backlight
- aplica orientação por `MADCTL`
- envia comandos por polling
- envia blocos de pixels RGB565 por DMA
- espera transferências pendentes quando necessário
- permite sequência de inicialização padrão ou customizada

### Estruturas principais

- `st7796_handle_t`
  Handle opaco da instância do driver
- `st7796_config_t`
  Configuração completa do display, barramento, orientação e DMA
- `st7796_init_cmd_t`
  Estrutura para sequência de init customizada

### API pública do `st7796.h`

- `st7796_new()`
  Cria a instância do driver
- `st7796_del()`
  Libera os recursos do driver
- `st7796_reset()`
  Reseta o painel
- `st7796_init()`
  Executa a sequência de inicialização
- `st7796_set_display_on()`
  Liga ou desliga a imagem
- `st7796_set_sleep()`
  Entra ou sai do modo sleep
- `st7796_set_invert()`
  Ativa ou desativa inversão de cor
- `st7796_set_backlight()`
  Controla o backlight, quando configurado
- `st7796_set_gap()`
  Ajusta offsets lógicos
- `st7796_set_rotation()`
  Atualiza espelhamento e troca de eixos
- `st7796_tx_param()`
  Envia comandos curtos por polling
- `st7796_set_address_window()`
  Programa a janela de escrita na GRAM
- `st7796_draw_bitmap_blocking()`
  Envia pixels por DMA aguardando a conclusão
- `st7796_draw_bitmap_async()`
  Envia pixels por DMA sem bloquear
- `st7796_wait_all_dma_done()`
  Aguarda a fila de DMA esvaziar
- `st7796_alloc_dma_buffer()`
  Aloca buffer válido para DMA
- `st7796_get_width()`
  Retorna a largura lógica
- `st7796_get_height()`
  Retorna a altura lógica

## Driver do Touch FT6336U

O `FT6336U` foi implementado como módulo independente usando o novo driver mestre de `I2C` do `ESP-IDF`.

### APIs utilizadas

- `i2c_new_master_bus()`
- `i2c_master_bus_add_device()`
- `i2c_master_transmit()`
- `i2c_master_transmit_receive()`

### O que o driver faz

- cria o barramento `I2C`
- adiciona o device do touch no barramento
- faz reset opcional do controlador
- lê e escreve registradores
- lê firmware ID e chip ID
- lê até dois pontos de toque
- aplica transformação de coordenadas

### Estruturas principais

- `ft6336u_handle_t`
  Handle opaco da instância
- `ft6336u_config_t`
  Configuração de GPIO, clock, limites e transformação
- `ft6336u_point_t`
  Representa um ponto individual de toque
- `ft6336u_touch_data_t`
  Resultado da leitura completa do quadro atual

### API pública do `ft6336u.h`

- `ft6336u_new()`
  Cria a instância do driver
- `ft6336u_del()`
  Libera os recursos
- `ft6336u_reset()`
  Executa reset por hardware quando configurado
- `ft6336u_init()`
  Inicializa o controlador e valida comunicação
- `ft6336u_read_reg()`
  Lê um registrador de 8 bits
- `ft6336u_write_reg()`
  Escreve um registrador de 8 bits
- `ft6336u_read_touch_data()`
  Lê o quadro atual de toque
- `ft6336u_is_interrupt_active()`
  Consulta a linha de interrupção
- `ft6336u_set_transform()`
  Atualiza `swap_xy`, `mirror_x` e `mirror_y`
- `ft6336u_get_firmware_id()`
  Retorna o firmware ID do controlador
- `ft6336u_get_chip_id()`
  Retorna o chip ID do controlador

## Integração com LVGL

Todo o código específico de `LVGL` foi movido para `lvgl_app.c`, deixando o `main.c` focado apenas no bootstrap de hardware.

### O que o módulo `lvgl_app` faz

- chama `lv_init()`
- cria o `lv_display`
- configura formato de cor `RGB565`
- cria buffers parciais de renderização
- registra o callback de flush para o `ST7796`
- cria o `lv_indev` do touch
- registra o callback de leitura do `FT6336U`
- cria o timer de tick do `LVGL`
- cria uma task dedicada para `lv_timer_handler()`
- monta uma tela de demonstração

### API pública do `lvgl_app.h`

- `lvgl_app_start(st7796_handle_t lcd, ft6336u_handle_t touch)`
  Sobe toda a camada gráfica usando os drivers já inicializados

### Callback de flush

O callback de flush recebe a área gerada pelo `LVGL` e chama:

- `st7796_draw_bitmap_blocking()`

Com isso, cada retângulo renderizado pelo `LVGL` é enviado ao display no formato RGB565.

### Callback de touch

O callback de leitura:

- chama `ft6336u_read_touch_data()`
- verifica se existe toque válido
- alimenta `data->state`
- entrega `data->point.x` e `data->point.y` para o `LVGL`

### Task dedicada do LVGL

O `LVGL` roda em uma task separada para evitar stack overflow na `main task`.

Parâmetros configuráveis:

- `ST7796_LVGL_TASK_STACK_SIZE`
- `ST7796_LVGL_TASK_PRIORITY`

## Demo Atual

A interface atual foi pensada para validar rapidamente:

- inicialização do display
- renderização parcial
- flush do `LVGL`
- funcionamento do touch
- coerência entre orientação do LCD e do touch

Elementos da demo:

- título com identificação do projeto
- subtítulo com a pilha usada
- botão central
- texto de rodapé

Comportamento:

- o botão fica azul no estado normal
- o botão muda para vermelho quando é pressionado
- o botão volta para azul quando o toque é liberado

Isso permite validar o touch visualmente sem precisar instrumentar logs a cada toque.

## Configuração de Hardware

Toda a configuração do projeto fica concentrada em:

- `main/st7796_port.h`

Esse arquivo centraliza tanto os pinos quanto os parâmetros de ajuste do LCD, do touch e do runtime do `LVGL`.

### Defines do display

Pinos do barramento e controle:

- `ST7796_PIN_RESET`
- `ST7796_PIN_BACKLIGHT`
- `ST7796_PIN_DC`
- `ST7796_PIN_WR`
- `ST7796_PIN_CS`
- `ST7796_PIN_D0`
- `ST7796_PIN_D1`
- `ST7796_PIN_D2`
- `ST7796_PIN_D3`
- `ST7796_PIN_D4`
- `ST7796_PIN_D5`
- `ST7796_PIN_D6`
- `ST7796_PIN_D7`

Parâmetros elétricos e de transferência:

- `ST7796_BACKLIGHT_ON_LEVEL`
- `ST7796_PIXEL_CLOCK_HZ`
- `ST7796_DMA_QUEUE_DEPTH`
- `ST7796_DMA_BURST_SIZE`

Geometria e buffers:

- `ST7796_H_RES`
- `ST7796_V_RES`
- `ST7796_DRAW_BUFFER_LINES`
- `ST7796_X_GAP`
- `ST7796_Y_GAP`

Orientação e formato:

- `ST7796_SWAP_XY`
- `ST7796_MIRROR_X`
- `ST7796_MIRROR_Y`
- `ST7796_INVERT_COLORS`
- `ST7796_BGR_ORDER`
- `ST7796_SWAP_COLOR_BYTES`
- `ST7796_PCLK_ACTIVE_NEG`
- `ST7796_PCLK_IDLE_LOW`

Parâmetros do runtime gráfico:

- `ST7796_LVGL_TASK_STACK_SIZE`
- `ST7796_LVGL_TASK_PRIORITY`

### Defines do touch

Pinos:

- `FT6336U_PIN_INT`
- `FT6336U_PIN_SDA`
- `FT6336U_PIN_SCL`
- `FT6336U_PIN_RST`

Parâmetros:

- `FT6336U_I2C_CLOCK_HZ`
- `FT6336U_SWAP_XY`
- `FT6336U_MIRROR_X`
- `FT6336U_MIRROR_Y`
- `FT6336U_SKIP_RESET`

## Reset Compartilhado Entre LCD e Touch

No hardware atual, o reset do touch está multiplexado com o reset do display:

- `ST7796_PIN_RESET = GPIO4`
- `FT6336U_PIN_RST = GPIO4`

Por isso, o fluxo adotado foi:

1. o LCD executa o reset físico
2. o touch inicializa depois
3. o touch não tenta gerar um segundo reset dedicado

Esse comportamento é controlado por:

- `FT6336U_SKIP_RESET`

## Memória e Estratégia de Buffer

O projeto não usa framebuffer completo da tela em RAM interna.

Em vez disso, usa buffers parciais para o `LVGL` renderizar blocos menores e enviar esses blocos por DMA.

Exemplo com a configuração atual:

```text
largura = 320 px
linhas por bloco = 40
formato = RGB565 = 2 bytes por pixel
```

Tamanho de um buffer:

```text
320 x 40 x 2 = 25600 bytes
```

Essa estratégia reduz pressão de memória e torna o projeto mais seguro para o `ESP32-S3`.

## Build

Com o ambiente do `ESP-IDF` carregado:

```powershell
& 'C:\esp\v5.5.3\export.ps1'
idf.py build
```

Para gravar e abrir o monitor serial:

```powershell
idf.py -p COMx flash monitor
```

## Estado Atual do Projeto

Já implementado:

- driver `ST7796` com `I8080 8-bit`
- envio de comandos por polling
- envio de pixel data por DMA
- driver `FT6336U` via `I2C`
- integração do touch com `LVGL`
- módulo `lvgl_app` separado do `main.c`
- demo gráfica com botão reativo ao toque
- tratamento de reset compartilhado
- configuração centralizada em `st7796_port.h`

## Próximos Passos Sugeridos

- adicionar calibração visual do touch
- criar tela de diagnóstico com coordenadas X e Y
- adicionar sequência de init específica do módulo ST7796 usado no hardware final
- criar infraestrutura de múltiplas telas no `LVGL`
- integrar widgets e lógica da aplicação final
- adicionar capturas de tela ou fotos do hardware funcionando

## Para Quem Este Projeto É Útil

- desenvolvimento de HMI embarcada com `ESP32-S3`
- estudo de LCD paralelo com `esp_lcd`
- estudo de integração `LVGL + touch capacitivo`
- base de firmware para produtos com `ST7796 + FT6336U`

