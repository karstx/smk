kb_dir = meson.current_source_dir()

keyboards += {
    'leobog-hi75c-pro' : {
        'dir' : kb_dir,
        'platform' : 'sh68f90',
        'icp_part' : 'sh68f90a',  # the part name sinodude programs it as, over ICP
        'src' : files(
            'user_matrix.c',
            'user_init.c',
            'user_sleep.c',
            'kb.c',
            'encoder.c',
        ),
        'boot_src' : files('user_matrix.c', 'user_init.c'),
        'layouts' : {
            'default' : {
                'dir' : kb_dir / 'layouts/default',
                'src' : files(
                    'layouts/default/indicators.c',
                    'layouts/default/layout.c',
                ),
            },
            # LED bring-up: fixed test patterns selected with Fn+0..6
            'ledtest' : {
                'dir' : kb_dir / 'layouts/ledtest',
                'src' : files(
                    'layouts/ledtest/indicators.c',
                    'layouts/ledtest/layout.c',
                ),
            },
        },
        'options' : {
            'vendor_id' : '0x258a',
            'product_id' : '0x010c',
            'manufacturer' : 'Leobog',
            'product' : 'Hi75C Pro',
            'wireless' : 'rf_uart',
            'led_rows' : '6',
            'led_cols' : '15',
            'led_cx2' : '14',
            'led_cy2' : '5',
        },
    },
}
