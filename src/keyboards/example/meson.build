keyboards += {
    'example' : {
        'inc' : include_directories('.'),
        'platform' : 'sh68f90',
        'src' : files(
            'user_matrix.c',
            'user_sleep.c',
            'kb.c',
        ),
        'layouts' : {
            'default' : {
                'inc' : include_directories('layouts/default'),
                'src' : files('layouts/default/layout.c'),
            },
        },
        'options' : {},
    },
}
