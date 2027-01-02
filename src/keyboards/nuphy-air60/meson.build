keyboards += {
    'nuphy-air60' : {
        'inc' : include_directories('.'),
        'platform' : 'sh68f90',
        'icp_part' : 'sh68f90a',  # the part name sinodude programs it as, over ICP
        'src' : files(
            'user_matrix.c',
            'user_init.c',
            'user_sleep.c',
            'kb.c',
        ),
        'boot_src' : files('user_matrix.c', 'user_init.c'),
        'layouts' : {
            'default' : {
                'inc' : include_directories('layouts/default'),
                'src' : files(
                    'layouts/default/indicators.c',
                    'layouts/default/layout.c',
                ),
            },
        },
        'options' : {
            'vendor_id' : '0x05ac',
            'product_id' : '0x024f',
            'wireless' : 'bk3632',
            'led_subframe_us' : '160',
            'led_rows' : '5',
            'led_cols' : '16',
            'led_cx2' : '13',
            'led_cy2' : '4',
        },
    },
}
