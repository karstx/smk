wireless_modules += {
    # Radio module on the EUART, framed as `01 cmd ... cksum` (Leobog Hi75C Pro):
    # see docs/keyboards/leobog-hi75c-pro.md.
    'rf_uart' : {
        'src' : files('rf_uart.c'),
        'inc' : [meson.current_source_dir(), inc_peripherals],
        'args' : ['-DRF_UART_ENABLED=1'],
    },
}
