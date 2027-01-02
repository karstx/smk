project(
    'smk',
    'c',
    version : 'alpha',
    meson_version : '>=1.13.0',
    default_options : {'c_std' : 'c23', 'werror' : true},
)

cc = meson.get_compiler('c')
if cc.get_id() != 'sdcc'
    error('smk builds with SDCC: configure with --cross-file cross-file/sdcc-mcs51.ini')
endif

env = environment()
env.set('DEBUG', '1')

default_options = {
    'watchdog_enable' : '1',
    'nvm' : 'flash',
    'vendor_id' : '0x258a',
    'product_id' : '0xdead',
    'boot_stock_scramble' : '0',
}

fs = import('fs')

dir_base = meson.current_source_dir()

inc_base = [include_directories('.')]
src_smk = []
src_libc = []
src_kb = []
src_user = []
platforms = {}
wireless_modules = {}
nvm_modules = {}
keyboards = {}
mice = {}

subdir('src')

only_keyboard = get_option('keyboard')
only_layout = get_option('keyboard_layout')
if only_keyboard != ''
    if not keyboards.has_key(only_keyboard)
        error('unknown keyboard @0@, expected one of: @1@'.format(only_keyboard, ', '.join(keyboards.keys())))
    endif
    if only_layout != '' and not keyboards[only_keyboard]['layouts'].has_key(only_layout)
        error(
            'keyboard @0@ has no layout @1@, expected one of: @2@'.format(
                only_keyboard,
                only_layout,
                ', '.join(keyboards[only_keyboard]['layouts'].keys()),
            ),
        )
    endif
    keyboards = {only_keyboard : keyboards[only_keyboard]}
elif only_layout != ''
    error('keyboard_layout needs keyboard to be set as well')
endif

cc_model_args = ['--model-large', '--stack-auto']
app_overrides = ['optimization=2']

cc_base_args = cc_model_args + ['-DSMK_VERSION=@0@'.format(meson.project_version())]

# The bootloader has no ISRs and no reentrancy, and has to fit between the
# application and its own entry stub, so it trades the application's memory
# model for the small one.
cc_model_boot_args = ['--model-small']
boot_overrides = ['optimization=s', 'debug=false']

if get_option('nkro').enabled()
    cc_base_args += '-DNKRO_ENABLE=1'
endif

if get_option('isp').enabled()
    cc_base_args += '-DISP_ENABLE=1'
endif

if get_option('sleep').enabled()
    cc_base_args += '-DSLEEP_ENABLE=1'
endif

if get_option('debug')
    cc_base_args += '-DDEBUG=1'

    debug_sink = get_option('debug_sink')
    if debug_sink == 'console' or debug_sink == 'both'
        cc_base_args += '-DDEBUG_SINK_CONSOLE=1'
    endif
    if debug_sink == 'uart' or debug_sink == 'both'
        cc_base_args += '-DDEBUG_SINK_UART=1'
    endif
endif

usb_string_defines = {
    'manufacturer' : 'USB_STR_MANUFACTURER',
    'product' : 'USB_STR_PRODUCT',
    'serial' : 'USB_STR_SERIAL',
}

packihx = find_program('packihx', required : true)
sinowisp = find_program('sinowisp', required : true)

# Only the *_full_flash targets need it -- writing the bootloader means ICP,
# because neither bootloader will write its own region -- so a tree without it
# still builds everything.
sinodude = find_program('sinodude', required : false)
if not sinodude.found()
    message('sinodude not found: skipping the *_full_flash targets (ICP writes)')
endif
icp_args = ['--power', get_option('icp_power')]
if get_option('icp_programmer') == 'sinodude-serial'
    icp_args = ['--port', get_option('icp_port')]
endif

py = find_program('python3', required : true)

# Fails the build on an unclaimed interrupt vector, or on an ISR-reachable function
# sharing SDCC's static overlay with a main-loop one (project_sdcc_isr_overlay_collision).
check_interrupts = files('utils/check_interrupts.py')

# Resolves the bootloader entry chord to matrix positions out of a board's layout,
# and splices a built bootloader and application into one full-flash image.
boot_chord_gen = files('utils/boot_chord_gen.py')
boot_image_gen = files('utils/boot_image.py')

# Fails the build if the linked bootloader does not start where reset lands or
# put its entry stub where the application's isp_jump() goes.
boot_check = files('utils/boot_check.py')

# Bakes per-device LED animation geometry into ROM tables (see utils/led_geometry_gen.c).
gen_led_geometry = executable(
    'led_geometry_gen',
    'utils/led_geometry_gen.c',
    native : true,
    override_options : ['optimization=2'],
)

lib_user = static_library(
    'user',
    src_user + src_kb,
    c_args : cc_base_args,
    include_directories : inc_base,
    override_options : app_overrides,
)

foreach keyboard, board : keyboards
    platform = board['platform']
    if not platforms.has_key(platform)
        error('unsupported platform: @0@ (keyboard @1@)'.format(platform, keyboard))
    endif

    spec = platforms[platform]
    options = default_options + board['options']
    bootloader_addr = spec['flash_size'] - spec['bootloader_size']
    marker_addr = bootloader_addr - spec['sector_size']

    platform_cc_args = ['-DFREQ_SYS=@0@'.format(spec['freq_sys'])]

    if spec['settings_store'] == 'flash'
        settings_addr = marker_addr - spec['sector_size']
        code_size = settings_addr
        platform_cc_args += [
            '-DFLASH_CFG_ADDR=@0@u'.format(settings_addr),
            '-DFLASH_CFG_SIZE=@0@u'.format(spec['sector_size']),
            '-DFLASH_MARKER_ADDR=@0@u'.format(marker_addr),
        ]
    else
        # settings live outside the program flash, so code may run up to the marker sector
        code_size = marker_addr
    endif

    app_link_args = cc_model_args + [
        '--xram-loc',
        '0x0000',
        '--xram-size',
        '@0@'.format(spec['xram_size']),
        '--code-size',
        '@0@'.format(code_size),
    ]

    # The bootloader is one image per board rather than per layout: it scans the
    # matrix, not a keymap, and the chord resolves to the same positions either way.
    build_boot = get_option('boot').enabled() and spec.has_key('boot_core') and board.has_key('boot_src')

    if build_boot
        isp_entry_addr = spec['flash_size'] - 0x100

        layout_names = board['layouts'].keys()
        chord_layout = layout_names.contains('default') ? 'default' : layout_names[0]
        chord_layout_src = []
        foreach f : board['layouts'][chord_layout]['src']
            if fs.name(f) == 'layout.c'
                chord_layout_src += f
            endif
        endforeach
        chord_header = '@0@_boot_chord.h'.format(keyboard)

        boot_chord = custom_target(
            chord_header,
            input : chord_layout_src,
            output : chord_header,
            command : [py, boot_chord_gen, '@INPUT@', get_option('boot_chord')],
            capture : true,
        )

        boot_link_args = cc_model_boot_args + [
            '--xram-loc',
            '0x0000',
            '--xram-size',
            '@0@'.format(spec['xram_size']),
            '--code-loc',
            '@0@'.format(bootloader_addr),
            # keeps the bootloader proper below the ISP entry stub the linker puts at isp_entry_addr
            '--code-size',
            '@0@'.format(isp_entry_addr - bootloader_addr),
            '-Wl-bBOOTISP=@0@'.format(isp_entry_addr),
        ]

        boot_args = cc_model_boot_args + [
            '-DFREQ_SYS=@0@'.format(spec['freq_sys']),
            '-DWATCHDOG_ENABLE=@0@'.format(options['watchdog_enable']),
            '-DFLASH_FW_SIZE=@0@'.format(bootloader_addr),
            '-DFLASH_SECTOR_SIZE=@0@'.format(spec['sector_size']),
            '-DISP_PAGE_SIZE=@0@'.format(spec['isp_page_size']),
            '-DXRAM_SIZE=@0@'.format(spec['xram_size']),
            '-DEA_BIT_ASM=@0@'.format(spec['ea_bit']),
            '-DKEYBOARD_NAME="@0@"'.format(keyboard),
            '-DAPP_USB_ID="@0@:@1@"'.format(options['vendor_id'], options['product_id']),
            '-DBOOT_CHORD_HEADER="@0@"'.format(chord_header),
            '-DBOOT_STOCK_SCRAMBLE=@0@'.format(options['boot_stock_scramble']),
        ]

        boot_incs = inc_base + [inc_boot, spec['inc'], board['inc']]

        # an archive, so a board that defines a matrix hook itself wins over the default
        lib_boot_user = static_library(
            '@0@_boot_user'.format(keyboard),
            src_user_matrix_defaults,
            c_args : boot_args,
            include_directories : boot_incs,
            override_options : boot_overrides,
        )

        ihx_boot = executable(
            '@0@_boot'.format(keyboard),
            # smallest first: they fill the space ahead of a platform's code hole
            src_startup + src_reset + src_ldo + src_boot + src_delay + spec['boot_core'] + board['boot_src'] + boot_chord,
            c_args : boot_args,
            include_directories : boot_incs,
            link_args : boot_link_args,
            link_with : lib_boot_user,
            override_options : boot_overrides,
        )

        # The .hex depends on this, so a misplaced entry stub breaks the build.
        boot_placement = custom_target(
            '@0@_boot-check'.format(keyboard),
            input : ihx_boot,
            output : '@0@_boot.placement-ok'.format(keyboard),
            command : [
                py,
                boot_check,
                '--map',
                meson.current_build_dir() / '@0@_boot.map'.format(keyboard),
                '--base',
                '@0@'.format(bootloader_addr),
                '--entry',
                '@0@'.format(isp_entry_addr),
                '--stamp',
                '@OUTPUT@',
            ],
        )

        hex_boot = custom_target(
            '@0@_boot.hex'.format(keyboard),
            input : ihx_boot,
            output : '@0@_boot.hex'.format(keyboard),
            capture : true,
            install : true,
            install_dir : 'firmware',
            depends : boot_placement,
            command : [packihx, '@INPUT@'],
        )

        if sinodude.found() and board.has_key('icp_part')
            # Reset at 0x0000 must already jump to the bootloader, as the stock one lays it out.
            run_target(
                '@0@_boot_flash'.format(keyboard),
                command : [
                    sinodude,
                    'write',
                    '--flash',
                    hex_boot.full_path(),
                    '-c',
                    get_option('icp_programmer'),
                    '-p',
                    board['icp_part'],
                    '--start_addr',
                    '@0@'.format(bootloader_addr),
                    '--end_addr',
                    '@0@'.format(spec['flash_size']),
                ] + icp_args,
                depends : hex_boot,
            )

            message('target available: @0@_boot.hex, flash: @0@_boot_flash'.format(keyboard))
        else
            message('target available: @0@_boot.hex'.format(keyboard))
        endif
    endif

    if options.has_key('led_subframe_us')
        platform_cc_args += '-DLED_SUBFRAME_US=@0@'.format(options['led_subframe_us'])
    endif

    foreach layout, variant : board['layouts']
        if only_layout != '' and layout != only_layout
            continue
        endif

        src_main = src_smk + src_libc + spec['src']
        inc_dirs = inc_base + [spec['inc']]

        cc_args = cc_base_args + platform_cc_args + [
            '-DWATCHDOG_ENABLE=@0@'.format(options['watchdog_enable']),
            '-DUSB_VID=@0@'.format(options['vendor_id']),
            '-DUSB_PID=@0@'.format(options['product_id']),
            '-DKEYBOARD_NAME="@0@"'.format(keyboard),
            '-DLAYOUT_NAME="@0@"'.format(layout),
        ]

        foreach key, define : usb_string_defines
            value = get_option('usb_' + key)
            if value == ''
                value = options.get(key, '')
            endif
            if value != ''
                cc_args += '-D@0@="@1@"'.format(define, value)
            endif
        endforeach

        wireless = options.get('wireless', '')
        if wireless != ''
            if not wireless_modules.has_key(wireless)
                error('unsupported wireless module: @0@'.format(wireless))
            endif
            mod = wireless_modules[wireless]
            src_main += mod['src']
            inc_dirs += mod['inc']
            cc_args += mod['args']
        endif

        nvm = options.get('nvm', '')
        if nvm != ''
            if not nvm_modules.has_key(nvm)
                error('unsupported nvm: @0@'.format(nvm))
            endif
            mod = nvm_modules[nvm]
            src_main += mod['src']
            inc_dirs += mod['inc']
            cc_args += mod['args']
        endif

        src_main += board['src'] + variant['src']
        inc_dirs += [board['inc'], variant['inc']]

        prefix = '@0@_@1@_'.format(keyboard, layout)

        # the header carries the matrix sizes for the board's _Static_assert, the source the tables behind user_led_*
        geom_src = []
        if options.has_key('led_cols')
            geom_args = [options['led_rows'], options['led_cols'], options['led_cx2'], options['led_cy2']]
            foreach kind, ext : {'header' : 'h', 'source' : 'c'}
                geom_src += custom_target(
                    prefix + 'led_geometry.' + ext,
                    output : prefix + 'led_geometry.' + ext,
                    command : [gen_led_geometry, kind] + geom_args,
                    capture : true,
                )
            endforeach
            cc_args += '-DLED_GEOMETRY_HEADER="@0@led_geometry.h"'.format(prefix)
        endif

        ihx_smk = executable(
            prefix + 'smk',
            src_main + geom_src,
            c_args : cc_args,
            include_directories : inc_dirs,
            link_args : app_link_args,
            link_with : lib_user,
            override_options : app_overrides,
        )

        # The .hex depends on this, so a violation breaks the build.
        interrupt_check = custom_target(
            '@0@interrupt-check'.format(prefix),
            input : ihx_smk,
            output : '@0@smk.interrupts-ok'.format(prefix),
            command : [
                py,
                check_interrupts,
                '--src',
                spec['dir'],
                '--asmdir',
                meson.current_build_dir() / '@0@smk.ihx.p'.format(prefix),
                '--map',
                meson.current_build_dir() / '@0@smk.map'.format(prefix),
                '--stamp',
                '@OUTPUT@',
            ],
        )

        hex_smk_target_name = '@0@smk.hex'.format(prefix)
        hex_smk = custom_target(
            hex_smk_target_name,
            input : ihx_smk,
            output : hex_smk_target_name,
            capture : true,
            install : true,
            install_dir : 'firmware',
            depends : interrupt_check,
            command : [packihx, '@INPUT@'],
        )

        if build_boot
            hex_full = custom_target(
                '@0@full.hex'.format(prefix),
                input : [hex_smk, hex_boot],
                output : '@0@full.hex'.format(prefix),
                capture : true,
                install : true,
                install_dir : 'firmware',
                command : [
                    py,
                    boot_image_gen,
                    '@INPUT0@',
                    '@INPUT1@',
                    '@0@'.format(spec['flash_size']),
                    '@0@'.format(spec['bootloader_size']),
                ],
            )

            if sinodude.found() and board.has_key('icp_part')
                # Writes the whole code flash, stock bootloader included. Code
                # options are left alone; only ICP can put this image on a board.
                run_target(
                    '@0@full_flash'.format(prefix),
                    command : [
                        sinodude,
                        'write',
                        '--flash',
                        hex_full.full_path(),
                        '-c',
                        get_option('icp_programmer'),
                        '-p',
                        board['icp_part'],
                    ] + icp_args,
                    depends : hex_full,
                )

                message('target available: @0@full.hex, flash: @0@full_flash'.format(prefix))
            else
                message('target available: @0@full.hex'.format(prefix))
            endif
        endif

        flash_target_name = '@0@flash'.format(prefix)
        run_target(
            flash_target_name,
            # SMK's bootloader reboots on request on every board, including those whose stock one could not
            command : [sinowisp, 'write', '-d', keyboard, '--reboot', 'true', '--force', hex_smk.full_path()],  # TODO: try to remove the need for --force
            depends : hex_smk,
        )

        message('target available: @0@, flash: @1@'.format(hex_smk_target_name, flash_target_name))
    endforeach
endforeach

# Mice: standalone sino51lib applications (see src/mice), written through the
# stock ISP bootloader by sinowisp using the device's own VID:PID.
igm3000_verify = files('tools/igm3000/verify.py')

foreach mouse_name, mouse : mice
    spec = platforms[mouse['platform']]

    mouse_args = cc_model_args + [
        '--xram-size',
        '@0@'.format(spec['xram_size']),
        '-DFREQ_SYS=@0@'.format(spec['freq_sys']),
        '--code-size',
        '@0@'.format(spec['flash_size'] - spec['bootloader_size'] - spec['sector_size']),
        '-DWATCHDOG_ENABLE=1',
    ]

    mouse_incs = ['-I' + mouse['dir'], '-I' + dir_base, '-I' + spec['dir'], '-I' + dir_base / 'src/sino51lib']

    mouse_prefix = '@0@_'.format(mouse_name)

    mouse_compiler = generator(
        py,
        output : '@BASENAME@.rel',
        depfile : '@BASENAME@.d',
        arguments : [sdcc_compile, '@DEPFILE@', cc.full_path()] + mouse_args + mouse_incs + ['-c', '@INPUT@', '-o', '@OUTPUT@'],
    )

    mouse_rel = mouse_compiler.process(
        mouse['src'] + src_startup + src_delay + src_ldo + src_isp + spec['example_core'] + spec['example_usbhw'],
    )

    mouse_ihx = custom_target(
        mouse_prefix + 'smk.ihx',
        input : mouse_rel,
        output : mouse_prefix + 'smk.ihx',
        command : [cc, mouse_args, '-o', '@OUTPUT@', '@INPUT@'],
    )

    mouse_hex = custom_target(
        mouse_prefix + 'smk.hex',
        input : mouse_ihx,
        output : mouse_prefix + 'smk.hex',
        capture : true,
        install : true,
        install_dir : 'firmware',
        command : [packihx, '@INPUT@'],
    )

    # --force: the image is smaller than the application region and gets zero-padded
    run_target(
        mouse_prefix + 'flash',
        command : [
            sinowisp,
            'write',
            '-p',
            mouse['platform'],
            '--vendor_id',
            mouse['vendor_id'],
            '--product_id',
            mouse['product_id'],
            '--force',
            mouse_hex.full_path(),
        ],
        depends : mouse_hex,
    )

    if mouse_name == 'isy-igm3000'
        # Emulator-based pre-flash checks (tools/igm3000): safety paths, USB, sensors.
        test(
            mouse_prefix + 'verify',
            py,
            args : [
                igm3000_verify,
                mouse_ihx.full_path(),
                meson.current_build_dir() / mouse_prefix + 'smk.map',
                '--quick',
            ],
            depends : mouse_ihx,
            timeout : 600,
        )
    endif

    message('target available: @0@smk.hex, flash: @0@flash'.format(mouse_prefix))
endforeach

example_hexes = []

foreach example : sino51lib_examples
    foreach platform : example['parts']
        spec = platforms[platform]

        ex_args = cc_model_args + ['-DFREQ_SYS=@0@'.format(spec['freq_sys']), '-DWATCHDOG_ENABLE=1'] + example['args']
        ex_link_args = cc_model_args + [
            '--xram-loc',
            '0x0000',
            '--xram-size',
            '@0@'.format(spec['xram_size']),
            '--code-size',
            '@0@'.format(spec['flash_size'] - spec['bootloader_size'] - spec['sector_size']),
        ]

        ex_incs = [spec['inc'], inc_sino51lib, example.get('inc', [])]

        ex_prefix = 'ex-@0@-@1@'.format(example['name'], platform)

        ex_src = example['src'] + spec['example_core']
        if example.has_key('extra')
            ex_src += spec[example['extra']]
        endif

        ex_ihx = executable(
            ex_prefix,
            ex_src,
            c_args : ex_args,
            include_directories : ex_incs,
            link_args : ex_link_args,
            override_options : ['optimization=2', 'debug=false'],
            build_by_default : false,
        )

        example_hexes += custom_target(
            ex_prefix + '.hex',
            input : ex_ihx,
            output : ex_prefix + '.hex',
            capture : true,
            command : [packihx, '@INPUT@'],
        )
    endforeach
endforeach

alias_target('examples', example_hexes)

# Simulator-based firmware tests, run in the patched uCsim simulator (flake
# package ucsim-sh68f90). Discovers every tests/test_*.py so new test files are
# picked up automatically. Only registered when both the simulator and python3
# are available; the suite itself skips if no firmware .hex has been built yet.
sim = find_program('ucsim-sh68f90', required : false)
py = find_program('python3', required : false)
if sim.found() and py.found()
    test(
        'sim-tests',
        py,
        args : ['-m', 'unittest', 'discover', '-s', join_paths(dir_base, 'tests'), '-t', join_paths(dir_base, 'tests')],
        env : {'SMK_UCSIM' : sim.full_path()},
        # full suite is ~30s locally and most tests boot through real init;
        # bump well above the meson 30s default so slower CI runners pass.
        timeout : 300,
    )
endif
