OUTPUT_ARCH(riscv)
ENTRY(_start)
MEMORY {
    FLASH (rx) : ORIGIN = 0x48000000, LENGTH = 256K
    CODE (rx)  : ORIGIN = 0, LENGTH = 0x92ce
    SRAM (rw)  : ORIGIN = 0x100000, LENGTH = 256K
}
stack_top = 0x140000;
early_stack = 0x140000;
__global_pointer$ = 0x106c18;
configure_window = 0x48000060;
run_timing = 0;
enter_runtime = 0x48006640;


rom_copy = 0x80318;
rom_fill = 0x80410;


ram_load = 0x4800f948;
ram_size = LENGTH(CODE);
data_load = 0x48018c20;
SECTIONS {
    .reset 0x48000000 : { *(.reset) } > FLASH
    .spi_byte 0x48001074 : { *(.spi_byte) } > FLASH
    .quad_enable 0x48001094 : { *(.quad_enable) *(.flash_start) } > FLASH
    .flash_init 0x480012e4 : { *(.flash_init) *(.spi_helpers) } > FLASH
    .flash_timing 0x48001368 : { *(.flash_timing) *(.profile_flat) } > FLASH
    .vectors 0x48001500 : { *(.vectors) } > FLASH
    .vector_padding 0x480015ac : { *(.vector_padding) } > FLASH
    .default_bands 0x480015b0 : { *(.default_bands) *(.preview_change) } > FLASH
    .dac_clock 0x48001640 : { *(.dac_clock) *(.codec_helpers) *(.address_stage) *(.packet) } > FLASH
    .pcm_format 0x480019c0 : { *(.pcm_format) *(.profile_select) *(.format_data) *(.dre_apply) *(.rate_check) *(.vol_refresh) *(.vol_read) } > FLASH
    .dsd_format 0x48001e98 : { *(.dsd_format) *(.settings_allowed) } > FLASH
    .output_mode 0x48001f74 : { *(.output_mode) *(.prepare_body) *(.power_sequence) } > FLASH
    .pcm_a 0x480021ac : { *(.pcm_a) } > FLASH
    .pcm_b 0x480021d4 : { *(.pcm_b) } > FLASH
    .pcm_gain 0x480021fc : { *(.pcm_gain) } > FLASH
    .filter_load 0x4800222c : { *(.filter_load) *(.settings_valid) *(.filter_data) *(.gain_write) *(.pm_push) } > FLASH
    .dsd_setup 0x480023d0 : { *(.dsd_setup) } > FLASH
    .output_setup 0x48002408 : { *(.output_setup) } > FLASH
    .dsd_a 0x48002468 : { *(.dsd_a) } > FLASH
    .dsd_b 0x48002490 : { *(.dsd_b) } > FLASH
    .dsd_gain 0x480024b8 : { *(.dsd_gain) } > FLASH
    .power_down 0x480024e8 : { *(.power_down) *(.dma_control) } > FLASH
    .deep_power_down 0x48002588 : { *(.deep_power_down) *(.queue_body) } > FLASH
    .pcm_finish 0x48002628 : { *(.pcm_finish) } > FLASH
    .pcm_init 0x480026bc : { *(.pcm_init) *(.settings_latest) *(.usb_helpers) *(.input_table) } > FLASH
    .dsd_init 0x480028c0 : { *(.dsd_init) *(.adc_init) } > FLASH
    .dac_init 0x48002a04 : { *(.dac_init) } > FLASH
    .codec_power 0x48002a38 : { *(.codec_power) } > FLASH
    .codec_pin35 0x48002a68 : { *(.codec_pin35) } > FLASH
    .codec_pin34 0x48002a88 : { *(.codec_pin34) } > FLASH
    .set_pcm_gain 0x48002ab8 : { *(.set_pcm_gain) } > FLASH
    .set_dsd_gain 0x48002af8 : { *(.set_dsd_gain) } > FLASH
    .codec_status 0x48002b38 : { *(.codec_status) } > FLASH
    .shutdown_pair 0x48002b40 : { *(.shutdown_pair) } > FLASH
    .change_filter 0x48002b70 : { *(.change_filter) } > FLASH
    .i2c_prepare 0x48002cbc : { *(.i2c_prepare) } > FLASH
    .bind_codec 0x48002d1c : { *(.bind_codec) } > FLASH
    .mainloop 0x48002d6c : { *(.mainloop) } > FLASH
    .init_capture 0x48002d94 : { *(.init_capture) } > FLASH
    .clear_capture 0x48002dc8 : { *(.clear_capture) } > FLASH
    .init_bus 0x48002dfc : { *(.init_bus) } > FLASH
    .init_control 0x48002e0c : { *(.init_control) } > FLASH
    .activate_input 0x48002e38 : { *(.activate_input) } > FLASH
    .idle_audio 0x48002e54 : { *(.idle_audio) *(.rgb_body) } > FLASH
    .blink_led 0x48002fa4 : { *(.blink_led) *(.v_analog) } > FLASH
    .key_noop 0x48003138 : { *(.key_noop) } > FLASH
    .key_touch 0x4800313c : { *(.key_touch) } > FLASH
    .key_touch_second 0x48003144 : { *(.key_touch_second) } > FLASH
    .button_press 0x4800314c : { *(.button_press) *(.vol_step) } > FLASH
    .button_release 0x480031ec : { *(.button_release) *(.recovery_key) *(.report_slot) *(.key_touch_body) *(.step_level) } > FLASH
    .button_hold 0x4800346c : { *(.button_hold) } > FLASH
    .register_input 0x480034b8 : { *(.register_input) *(.button_hold_impl) } > FLASH
    .irq_frames 0x480035e4 : { *(.irq_frames) } > FLASH
    .pin_enable 0x4800412c : { *(.pin_enable) } > FLASH
    .pwm_pin 0x48004150 : { *(.pwm_pin) *(.fx_tone) } > FLASH
    .rgb_write 0x48004250 : { *(.rgb_write) *(.bank_save) } > FLASH
    .pwm7 0x480042e4 : { *(.pwm7) } > FLASH
    .input_enable 0x48004300 : { *(.input_enable) } > FLASH
    .default_controls 0x48004360 : { *(.default_controls) *(.recovery_name) *(.bypass_live) *(.bypass_preview) } > FLASH
    .init_ports 0x480043e0 : { *(.init_ports) *(.control_defaults) *(.rate_switch) } > FLASH
    .descriptors_full 0x48004554 : { *(.descriptors_full) *(.dre_select) *(.port_defaults) *(.rodata) *(.rodata.cst*) } > FLASH
    .control_a 0x4800501c : { *(.control_a) *(.profile_commit) *(.dre_bus) *(.audio_payload) } > FLASH
    .build_playback 0x48005468 : { *(.build_playback) *(.profile_read) *(.profile_helpers) *(.dre_report) } > FLASH
    .build_duplex 0x4800596c : { *(.build_duplex) *(.profile_valid) *(.profile_slot) *(.sin_kernel_body) *(.feedback_body) *(.play_init) *(.capture_transfer) *(.pm_swap) } > FLASH
    .build_hid 0x48006080 : { *(.build_hid) *(.v_harm) } > FLASH
    .descriptors_high 0x48006150 : { *(.descriptors_high) *(.fx_reset) } > FLASH
    .control_b 0x48006264 : { *(.control_b) *(.attach_phy) *(.report_init) *(.attach_body) *(.biquad_body) *(.v_filter) *(.vol_report) } > FLASH
    .handoff 0x48006640 : { *(.handoff) } > FLASH
    .default_vector 0x48006654 : { *(.default_vector) } > FLASH
    .schedule_timer 0x4800665c : { *(.schedule_timer) } > FLASH
    .common_vector 0x48006684 : { *(.common_vector) } > FLASH
    .program_dma 0x480067d8 : { *(.program_dma) } > FLASH
    .channel 0x48006890 : { *(.channel) } > FLASH
    .mask 0x480068c0 : { *(.mask) } > FLASH
    .enable 0x480068fc : { *(.enable) } > FLASH
    .relocate 0x48006940 : { *(.relocate) *(.panel_poll) } > FLASH
    .adc_gates 0x48006a60 : { *(.adc_gates) } > FLASH
    .analog_gate 0x48006a98 : { *(.analog_gate) } > FLASH
    .adc_clock_gate 0x48006abc : { *(.adc_clock_gate) } > FLASH
    .adc_divider 0x48006ae4 : { *(.adc_divider) *(.preview_read) } > FLASH
    .adc_rates 0x48006bbc : { *(.adc_rates) } > FLASH
    .adc_port 0x48006c74 : { *(.adc_port) } > FLASH
    .adc_mask 0x48006c8c : { *(.adc_mask) } > FLASH
    .adc_threshold 0x48006ce0 : { *(.adc_threshold) } > FLASH
    .adc_run 0x48006d0c : { *(.adc_run) } > FLASH
    .adc_options 0x48006d20 : { *(.adc_options) } > FLASH
    .adc_route 0x48006d84 : { *(.adc_route) *(.fx_set) } > FLASH
    .load_capture_hw 0x48006e98 : { *(.load_capture_hw) *(.vol_relink) } > FLASH
    .disable_capture 0x4800720c : { *(.disable_capture) } > FLASH
    .adc_active 0x480072bc : { *(.adc_active) } > FLASH
    .setup_sense 0x480072d8 : { *(.setup_sense) } > FLASH
    .adc_setup 0x48007398 : { *(.adc_setup) *(.mode_names) } > FLASH
    .capture_on 0x48007420 : { *(.capture_on) } > FLASH
    .capture_off 0x48007430 : { *(.capture_off) } > FLASH
    .sense_gates 0x4800744c : { *(.sense_gates) } > FLASH
    .sense_power 0x48007484 : { *(.sense_power) } > FLASH
    .sense_bias 0x480074a8 : { *(.sense_bias) } > FLASH
    .sense_gate 0x480074cc : { *(.sense_gate) } > FLASH
    .sense_divider 0x480074f4 : { *(.sense_divider) *(.shutdown_pair_body) } > FLASH
    .sense_rate 0x480075e0 : { *(.sense_rate) } > FLASH
    .sense_active 0x48007640 : { *(.sense_active) } > FLASH
    .eq_mode 0x4800765c : { *(.eq_mode) *(.phy_body) } > FLASH
    .eq_depth 0x480076d0 : { *(.eq_depth) } > FLASH
    .eq_bit4 0x48007708 : { *(.eq_bit4) } > FLASH
    .eq_gain 0x48007730 : { *(.eq_gain) } > FLASH
    .eq_source 0x480077a8 : { *(.eq_source) } > FLASH
    .eq_high 0x48007824 : { *(.eq_high) } > FLASH
    .eq_low 0x48007848 : { *(.eq_low) } > FLASH
    .eq_join 0x4800786c : { *(.eq_join) } > FLASH
    .eq_left 0x4800788c : { *(.eq_left) } > FLASH
    .eq_right 0x480078c4 : { *(.eq_right) } > FLASH
    .eq_b 0x480078fc : { *(.eq_b) } > FLASH
    .eq_a 0x4800791c : { *(.eq_a) } > FLASH
    .eq_option 0x4800793c : { *(.eq_option) } > FLASH
    .input_gate 0x480079ac : { *(.input_gate) } > FLASH
    .input_channels 0x480079cc : { *(.input_channels) } > FLASH
    .input_run 0x48007a20 : { *(.input_run) } > FLASH
    .input_width 0x48007a40 : { *(.input_width) } > FLASH
    .input_field 0x48007a84 : { *(.input_field) } > FLASH
    .input_switches 0x48007acc : { *(.input_switches) *(.empty_pad) *(.input_level_impl) } > FLASH
    .eq_write 0x48007be4 : { *(.eq_write) } > FLASH
    .input_level 0x48007c58 : { *(.input_level) } > FLASH
    .program_serial 0x48007ca4 : { *(.program_serial) *(.band_limit) *(.unit_control) } > FLASH
    .volume_code 0x48007f10 : { *(.volume_code) } > FLASH
    .pad_direction 0x48007f40 : { *(.pad_direction) } > FLASH
    .bias_pad 0x48007f64 : { *(.bias_pad) } > FLASH
    .i2c_clock 0x48007f90 : { *(.i2c_clock) } > FLASH
    .i2c_rate 0x48007fdc : { *(.i2c_rate) } > FLASH
    .i2c_byte 0x48008014 : { *(.i2c_byte) } > FLASH
    .i2c_data 0x48008060 : { *(.i2c_data) } > FLASH
    .spi_wait_byte 0x48008088 : { *(.spi_wait_byte) } > FLASH
    .panel_data 0x480080b0 : { *(.panel_data) } > FLASH
    .panel_word 0x480080d4 : { *(.panel_word) } > FLASH
    .panel_command 0x48008104 : { *(.panel_command) } > FLASH
    .panel_window 0x48008128 : { *(.panel_window) *(.settings_collect) } > FLASH
    .panel_clear 0x48008240 : { *(.panel_clear) } > FLASH
    .input_mode 0x48008290 : { *(.input_mode) *(.panel_word_impl) *(.spi_wait_byte_impl) *(.fx_report) } > FLASH
    .input_parameters 0x48008620 : { *(.input_parameters) } > FLASH
    .enable_input 0x48008698 : { *(.enable_input) *(.fx_pad) *(.vol_code) } > FLASH
    .wake_mask 0x48008840 : { *(.wake_mask) } > FLASH
    .wake_line 0x48008864 : { *(.wake_line) } > FLASH
    .aux_route 0x48008890 : { *(.aux_route) } > FLASH
    .record_dma 0x480088cc : { *(.record_dma) } > FLASH
    .copy_dma 0x48008958 : { *(.copy_dma) *(.arm_record) } > FLASH
    .capture_reset_hw 0x48008a3c : { *(.capture_reset_hw) } > FLASH
    .spi_status8 0x48008a50 : { *(.spi_status8) } > FLASH
    .spi_ready 0x48008a78 : { *(.spi_ready) } > FLASH
    .spi_send 0x48008aa0 : { *(.spi_send) } > FLASH
    .reset_bus 0x48008ad4 : { *(.reset_bus) } > FLASH
    .usb_clocks 0x48008b8c : { *(.usb_clocks) } > FLASH
    .phy_bit0 0x48008bbc : { *(.phy_bit0) } > FLASH
    .phy_bit2 0x48008bf0 : { *(.phy_bit2) } > FLASH
    .phy_bit1 0x48008c24 : { *(.phy_bit1) } > FLASH
    .address 0x48008c58 : { *(.address) } > FLASH
    .power 0x48008c6c : { *(.power) } > FLASH
    .usb_attach 0x48008c84 : { *(.usb_attach) *(.volume_helper) } > FLASH
    .power_status 0x48008d04 : { *(.power_status) } > FLASH
    .tx_interrupts 0x48008d10 : { *(.tx_interrupts) } > FLASH
    .selected_ep 0x48008d1c : { *(.selected_ep) } > FLASH
    .test_mode 0x48008d28 : { *(.test_mode) } > FLASH
    .rx_target 0x48008d3c : { *(.rx_target) } > FLASH
    .tx_max 0x48008d48 : { *(.tx_max) } > FLASH
    .rx_max 0x48008d5c : { *(.rx_max) } > FLASH
    .receive_samples 0x48008d84 : { *(.receive_samples) } > FLASH
    .endpoint_record 0x48008e44 : { *(.endpoint_record) } > FLASH
    .size_code 0x48008e5c : { *(.size_code) *(.record_body) *(.buffer_body) } > FLASH
    .clear_control_buffer 0x48008ee8 : { *(.clear_control_buffer) } > FLASH
    .biquad 0x48008f00 : { *(.biquad) *(.vol_switch) } > FLASH
    .level_value 0x48008fb4 : { *(.level_value) *(.convert_body) *(.calibration) *(.trim_code) *(.v_lag) } > FLASH
    .select_clock 0x48009358 : { *(.select_clock) } > FLASH
    .configure_tx 0x4800939c : { *(.configure_tx) *(.adc_setup_impl) *(.serial_divider_impl) *(.bank_report) } > FLASH
    .configure_rx 0x480096d0 : { *(.configure_rx) *(.widen_body) } > FLASH
    .write_divider 0x48009814 : { *(.write_divider) } > FLASH
    .port_format 0x48009840 : { *(.port_format) } > FLASH
    .port_flags 0x48009870 : { *(.port_flags) } > FLASH
    .port_pads 0x4800989c : { *(.port_pads) } > FLASH
    .port_route 0x480098e0 : { *(.port_route) } > FLASH
    .open_port 0x48009910 : { *(.open_port) } > FLASH
    .port_gate 0x48009990 : { *(.port_gate) } > FLASH
    .serial_divider 0x480099b8 : { *(.serial_divider) } > FLASH
    .port_off 0x480099ec : { *(.port_off) } > FLASH
    .port_on 0x48009a2c : { *(.port_on) } > FLASH
    .clear_key 0x48009a68 : { *(.clear_key) *(.pair_body) *(.dre_prefs) } > FLASH
    .power_value 0x48009b60 : { *(.power_value) *(.power_sign) *(.logarithm) *(.exponential) *(.fx_render) } > FLASH
    .angle_pair 0x4800a5cc : { *(.angle_pair) } > FLASH
    .square_root 0x4800a5f0 : { *(.square_root) *(.vol_valid) } > FLASH
    .root_bits 0x4800a6b4 : { *(.root_bits) *(.tiny_error_body) *(.huge_error_body) } > FLASH
    .math_error 0x4800a874 : { *(.math_error) } > FLASH
    .scaled_error 0x4800a87a : { *(.scaled_error) } > FLASH
    .tiny_error 0x4800a8b4 : { *(.tiny_error) } > FLASH
    .huge_error 0x4800a8c4 : { *(.huge_error) } > FLASH
    .pole_error 0x4800a8d4 : { *(.pole_error) } > FLASH
    .domain_error 0x4800a914 : { *(.domain_error) } > FLASH
    .zero_check 0x4800a956 : { *(.zero_check) } > FLASH
    .range_check 0x4800a980 : { *(.range_check) } > FLASH
    .cosine 0x4800a9d0 : { *(.cosine) *(.trig_body) } > FLASH
    .no_math_hook 0x4800aa7c : { *(.no_math_hook) } > FLASH
    .sine 0x4800aa80 : { *(.sine) *(.domain_error_body) } > FLASH
    .reduce_angle 0x4800ab30 : { *(.reduce_angle) *(.port_setup) } > FLASH
    .cos_kernel 0x4800b000 : { *(.cos_kernel) *(.settings_boot) } > FLASH
    .reduce_large 0x4800b2c8 : { *(.reduce_large) *(.power_body) } > FLASH
    .sin_kernel 0x4800bc38 : { *(.sin_kernel) *(.fx_path) *(.vol_mute) } > FLASH
    .absolute_value 0x4800bda8 : { *(.absolute_value) } > FLASH
    .round_down 0x4800bdb8 : { *(.round_down) *(.math_aux) *(.vol_start) *(.gain_timer) } > FLASH
    .scale_power 0x4800bf08 : { *(.scale_power) *(.range_aux) } > FLASH
    .subtract_double 0x4800c048 : { *(.subtract_double) } > FLASH
    .add_double 0x4800c04e : { *(.add_double) *(.greater_impl) *(.pair_shifts) *(.subtract_impl) } > FLASH
    .multiply_double 0x4800c280 : { *(.multiply_double) *(.fx_space) *(.bank_latest) *(.pm_status) } > FLASH
    .divide_double 0x4800c51c : { *(.divide_double) *(.settings_write) *(.pack_number) *(.normalize) *(.jam) *(.fx_upload) } > FLASH
    .widen_float 0x4800c920 : { *(.widen_float) *(.preview_value) } > FLASH
    .double_to_int 0x4800c97e : { *(.double_to_int) *(.pm_delay) } > FLASH
    .double_to_count 0x4800c9e4 : { *(.double_to_count) *(.wide_product) } > FLASH
    .int_to_double 0x4800ca4c : { *(.int_to_double) } > FLASH
    .count_to_double 0x4800cac4 : { *(.count_to_double) *(.uint_body) } > FLASH
    .greater_double 0x4800cb1c : { *(.greater_double) } > FLASH
    .less_double 0x4800cb20 : { *(.less_double) } > FLASH
    .unordered_double 0x4800cbb0 : { *(.unordered_double) } > FLASH
    .leading_zeroes 0x4800cbd8 : { *(.leading_zeroes) *(.unordered_double_impl) *(.int_body) } > FLASH
    .register_frames 0x4800cc52 : { *(.register_frames) } > FLASH
    .vip_entry 0x4800ccb4 : { *(.v_run) *(.v_init) *(.pm_ack) } > FLASH
    .constants 0x4800d000 : { *(.constants) } > FLASH
    .dac_write 0x0 : AT(ram_load+0x0) { *(.dac_write) } > CODE
    .dac_read 0x60 : AT(ram_load+0x60) { *(.dac_read) } > CODE
    .application_init 0xf4 : AT(ram_load+0xf4) { *(.application_init) *(.input_init) } > CODE
    .tick 0x428 : AT(ram_load+0x428) { *(.tick) } > CODE
    .init_play 0x468 : AT(ram_load+0x468) { *(.init_play) } > CODE
    .reset_play 0x4b0 : AT(ram_load+0x4b0) { *(.reset_play) } > CODE
    .early_board 0x4d0 : AT(ram_load+0x4d0) { *(.early_board) } > CODE
    .bus_divider 0x530 : AT(ram_load+0x530) { *(.bus_divider) } > CODE
    .ext_records 0x57c : AT(ram_load+0x57c) { *(.ext_records) } > CODE
    .configure_play 0x5ec : AT(ram_load+0x5ec) { *(.configure_play) *(.bank_read) } > CODE
    .request_reset 0x654 : AT(ram_load+0x654) { *(.request_reset) } > CODE
    .init_input 0x674 : AT(ram_load+0x674) { *(.init_input) } > CODE
    .input_alt 0x690 : AT(ram_load+0x690) { *(.input_alt) } > CODE
    .input_clear 0x6ac : AT(ram_load+0x6ac) { *(.input_clear) } > CODE
    .process_audio 0x6c8 : AT(ram_load+0x6c8) { *(.process_audio) *(.config_body) } > CODE
    .service_play 0x868 : AT(ram_load+0x868) { *(.service_play) *(.wake_body) *(.enter_body) } > CODE
    .check_play 0xaac : AT(ram_load+0xaac) { *(.check_play) } > CODE
    .service_bus 0xbbc : AT(ram_load+0xbbc) { *(.service_bus) *(.toggle_read) } > CODE
    .service_capture 0xd0c : AT(ram_load+0xd0c) { *(.service_capture) *(.load_levels_body) } > CODE
    .service_feedback 0xd88 : AT(ram_load+0xd88) { *(.service_feedback) *(.level_live) *(.init_settings_body) } > CODE
    .check_sample_event 0xe5c : AT(ram_load+0xe5c) { *(.check_sample_event) } > CODE
    .no_event 0xec4 : AT(ram_load+0xec4) { *(.no_event) } > CODE
    .reconnect 0xec8 : AT(ram_load+0xec8) { *(.reconnect) } > CODE
    .no_profile 0xefc : AT(ram_load+0xefc) { *(.no_profile) } > CODE
    .set_profile 0xf00 : AT(ram_load+0xf00) { *(.set_profile) } > CODE
    .init_settings 0xf04 : AT(ram_load+0xf04) { *(.init_settings) *(.quantize) } > CODE
    .poll_control 0xf74 : AT(ram_load+0xf74) { *(.poll_control) } > CODE
    .sync_streams 0xffc : AT(ram_load+0xffc) { *(.sync_streams) } > CODE
    .check_output 0x1030 : AT(ram_load+0x1030) { *(.check_output) } > CODE
    .capture_event4 0x1060 : AT(ram_load+0x1060) { *(.capture_event4) } > CODE
    .capture_event8 0x1084 : AT(ram_load+0x1084) { *(.capture_event8) } > CODE
    .play_event4 0x10a8 : AT(ram_load+0x10a8) { *(.play_event4) } > CODE
    .play_event8 0x10cc : AT(ram_load+0x10cc) { *(.play_event8) } > CODE
    .load_levels 0x10f0 : AT(ram_load+0x10f0) { *(.load_levels) *(.fx_limits) } > CODE
    .setup_input15 0x112c : AT(ram_load+0x112c) { *(.setup_input15) } > CODE
    .poll 0x1188 : AT(ram_load+0x1188) { *(.poll) } > CODE
    .exception_handler 0x12e0 : AT(ram_load+0x12e0) { *(.exception_handler) } > CODE
    .output_dma 0x12ec : AT(ram_load+0x12ec) { *(.output_dma) *(.clock_body) } > CODE
    .dma_irq 0x13ac : AT(ram_load+0x13ac) { *(.dma_irq) *(.pcm_lead) } > CODE
    .enable_eq 0x1554 : AT(ram_load+0x1554) { *(.enable_eq) } > CODE
    .eq_enabled 0x155c : AT(ram_load+0x155c) { *(.eq_enabled) } > CODE
    .run_band 0x1564 : AT(ram_load+0x1564) { *(.run_band) } > CODE
    .process_bands 0x157c : AT(ram_load+0x157c) { *(.process_bands) *(.port_ack) *(.eq_ctrl) } > CODE
    .gain_fraction 0x174c : AT(ram_load+0x174c) { *(.gain_fraction) } > CODE
    .q_fraction 0x1764 : AT(ram_load+0x1764) { *(.q_fraction) } > CODE
    .design_filter 0x1784 : AT(ram_load+0x1784) { *(.design_filter) *(.filter_math) } > CODE
    .design_band 0x1ecc : AT(ram_load+0x1ecc) { *(.design_band) *(.fraction_body) } > CODE
    .apply_setting 0x20d8 : AT(ram_load+0x20d8) { *(.apply_setting) *(.preview_state) *(.pm_state) } > CODE
    .button_repeat 0x213c : AT(ram_load+0x213c) { *(.button_repeat) *(.eq_defaults_impl) *(.fx_front) } > CODE
    .read_key_pin 0x2354 : AT(ram_load+0x2354) { *(.read_key_pin) } > CODE
    .scan_tick 0x237c : AT(ram_load+0x237c) { *(.scan_tick) } > CODE
    .route_key 0x238c : AT(ram_load+0x238c) { *(.route_key) } > CODE
    .key_ack 0x23f8 : AT(ram_load+0x23f8) { *(.key_ack) } > CODE
    .key_init 0x242c : AT(ram_load+0x242c) { *(.key_init) *(.key_bind_impl) } > CODE
    .key_bind 0x2494 : AT(ram_load+0x2494) { *(.key_bind) } > CODE
    .key_event 0x249c : AT(ram_load+0x249c) { *(.key_event) } > CODE
    .key_scan 0x24a4 : AT(ram_load+0x24a4) { *(.key_scan) *(.key_report) *(.key_emit) *(.key_timer_impl) *(.scan_list_impl) } > CODE
    .key_add 0x27a4 : AT(ram_load+0x27a4) { *(.key_add) } > CODE
    .key_remove 0x27cc : AT(ram_load+0x27cc) { *(.key_remove) } > CODE
    .scan_list 0x27fc : AT(ram_load+0x27fc) { *(.scan_list) } > CODE
    .key_timer 0x281c : AT(ram_load+0x281c) { *(.key_timer) } > CODE
    .init_audio 0x2858 : AT(ram_load+0x2858) { *(.init_audio) } > CODE
    .start_timer 0x28a8 : AT(ram_load+0x28a8) { *(.start_timer) } > CODE
    .schedule_gain 0x28e4 : AT(ram_load+0x28e4) { *(.schedule_gain) *(.reconnect_body) } > CODE
    .body8 0x292c : AT(ram_load+0x292c) { *(.body8) *(.recovery_attach) *(.profile_check) } > CODE
    .body11 0x29d0 : AT(ram_load+0x29d0) { *(.body11) } > CODE
    .body9 0x2a04 : AT(ram_load+0x2a04) { *(.body9) *(.preview_report) } > CODE
    .body10 0x2be8 : AT(ram_load+0x2be8) { *(.body10) } > CODE
    .uac1_entry 0x2bf4 : AT(ram_load+0x2bf4) { *(.uac1_entry) } > CODE
    .uac1_out 0x2c30 : AT(ram_load+0x2c30) { *(.uac1_out) } > CODE
    .complete_setup 0x2cbc : AT(ram_load+0x2cbc) { *(.complete_setup) } > CODE
    .uac1_in 0x2cf0 : AT(ram_load+0x2cf0) { *(.uac1_in) *(.reply) *(.put_value) *(.default_bands_body) *(.shelf_slope) } > CODE
    .transmit_a 0x2f68 : AT(ram_load+0x2f68) { *(.transmit_a) *(.record_filters) *(.record_start) *(.v_design) *(.v_coeff) } > CODE
    .dre_state 0x33c8 : AT(ram_load+0x33c8) { *(.dre_state) *(.vol_state) } > CODE
    .uac2_entry 0x33d4 : AT(ram_load+0x33d4) { *(.uac2_entry) *(.uac2_out) } > CODE
    .uac2_in 0x3484 : AT(ram_load+0x3484) { *(.uac2_in) *(.stereo_body) *(.swap_body) } > CODE
    .transmit_b 0x3870 : AT(ram_load+0x3870) { *(.transmit_b) *(.toggle_write) *(.apply_setting_impl) *(.body8_impl) *(.unpack_capture) *(.next_length) *(.fx_state) } > CODE
    .capture_level 0x3e34 : AT(ram_load+0x3e34) { *(.capture_level) *(.capture_pack_impl) *(.v_bass) } > CODE
    .capture_pack 0x4028 : AT(ram_load+0x4028) { *(.capture_pack) } > CODE
    .body21 0x4060 : AT(ram_load+0x4060) { *(.body21) } > CODE
    .pll_rate 0x407c : AT(ram_load+0x407c) { *(.pll_rate) *(.pll_gates) } > CODE
    .pll_frequency 0x4118 : AT(ram_load+0x4118) { *(.pll_frequency) } > CODE
    .core_frequency 0x41b0 : AT(ram_load+0x41b0) { *(.core_frequency) } > CODE
    .enable_pll 0x4260 : AT(ram_load+0x4260) { *(.enable_pll) } > CODE
    .pll_wait_lock 0x4270 : AT(ram_load+0x4270) { *(.pll_wait_lock) } > CODE
    .core_divider 0x42ac : AT(ram_load+0x42ac) { *(.core_divider) } > CODE
    .bypass_clock 0x42e8 : AT(ram_load+0x42e8) { *(.bypass_clock) } > CODE
    .clock_mask 0x42f4 : AT(ram_load+0x42f4) { *(.clock_mask) } > CODE
    .power_a 0x4314 : AT(ram_load+0x4314) { *(.power_a) } > CODE
    .power_b 0x4330 : AT(ram_load+0x4330) { *(.power_b) } > CODE
    .power_c 0x4350 : AT(ram_load+0x4350) { *(.power_c) } > CODE
    .power_all 0x436c : AT(ram_load+0x436c) { *(.power_all) } > CODE
    .sleep_gates 0x43a8 : AT(ram_load+0x43a8) { *(.sleep_gates) } > CODE
    .eq_enable 0x43c0 : AT(ram_load+0x43c0) { *(.eq_enable) } > CODE
    .eq_upload 0x43d8 : AT(ram_load+0x43d8) { *(.eq_upload) *(.recovery_run) } > CODE
    .eq_defaults 0x4468 : AT(ram_load+0x4468) { *(.eq_defaults) *(.eq_upload_impl) *(.bank_get) *(.fx_finish) } > CODE
    .init_multiplier 0x4574 : AT(ram_load+0x4574) { *(.init_multiplier) } > CODE
    .dispatch_event 0x45cc : AT(ram_load+0x45cc) { *(.dispatch_event) *(.profile_change) *(.rate_policy) *(.bank_commit) } > CODE
    .read_chunk 0x46f8 : AT(ram_load+0x46f8) { *(.read_chunk) } > CODE
    .event_defaults 0x477c : AT(ram_load+0x477c) { *(.event_defaults) *(.flash_begin) } > CODE
    .init_events 0x47d0 : AT(ram_load+0x47d0) { *(.init_events) *(.level_preview) *(.pm_queue) } > CODE
    .restore_controls 0x49a4 : AT(ram_load+0x49a4) { *(.restore_controls) *(.save_record) } > CODE
    .store_controls 0x4a50 : AT(ram_load+0x4a50) { *(.store_controls) *(.poll_end_impl) } > CODE
    .save_board 0x4afc : AT(ram_load+0x4afc) { *(.save_board) *(.recovery_identity) } > CODE
    .load_board 0x4b8c : AT(ram_load+0x4b8c) { *(.load_board) *(.flash_end) } > CODE
    .poll_end 0x4c48 : AT(ram_load+0x4c48) { *(.poll_end) *(.cfg_table) } > CODE
    .pad_bit9 0x4c94 : AT(ram_load+0x4c94) { *(.pad_bit9) } > CODE
    .select_pad 0x4cac : AT(ram_load+0x4cac) { *(.select_pad) } > CODE
    .pad_irq 0x4cc8 : AT(ram_load+0x4cc8) { *(.pad_irq) } > CODE
    .pad_sleep 0x4d44 : AT(ram_load+0x4d44) { *(.pad_sleep) } > CODE
    .i2c_start 0x4d6c : AT(ram_load+0x4d6c) { *(.i2c_start) *(.bus_command) } > CODE
    .i2c_read 0x4dc4 : AT(ram_load+0x4dc4) { *(.i2c_read) *(.body11_impl) } > CODE
    .i2c_send 0x4e24 : AT(ram_load+0x4e24) { *(.i2c_send) } > CODE
    .i2c_receive 0x4e68 : AT(ram_load+0x4e68) { *(.i2c_receive) *(.input_check) } > CODE
    .i2c_stop 0x4eb4 : AT(ram_load+0x4eb4) { *(.i2c_stop) *(.feedback_stage) } > CODE
    .spi_start 0x4f00 : AT(ram_load+0x4f00) { *(.spi_start) *(.pm_stop) } > CODE
    .read_adc 0x4f58 : AT(ram_load+0x4f58) { *(.read_adc) } > CODE
    .idle_input 0x4fd0 : AT(ram_load+0x4fd0) { *(.idle_input) } > CODE
    .input_timer 0x4fd4 : AT(ram_load+0x4fd4) { *(.input_timer) } > CODE
    .resume_input 0x4ff4 : AT(ram_load+0x4ff4) { *(.resume_input) } > CODE
    .pause_input 0x50a4 : AT(ram_load+0x50a4) { *(.pause_input) } > CODE
    .poll_input 0x5150 : AT(ram_load+0x5150) { *(.poll_input) } > CODE
    .sample_key 0x51c8 : AT(ram_load+0x51c8) { *(.sample_key) } > CODE
    .body3 0x525c : AT(ram_load+0x525c) { *(.body3) *(.pcm_stall) *(.pad_bit9_impl) } > CODE
    .delay_ms 0x533c : AT(ram_load+0x533c) { *(.delay_ms) } > CODE
    .delay_ticks 0x5374 : AT(ram_load+0x5374) { *(.delay_ticks) } > CODE
    .sense_filter 0x53ac : AT(ram_load+0x53ac) { *(.sense_filter) } > CODE
    .sense_option 0x53fc : AT(ram_load+0x53fc) { *(.sense_option) } > CODE
    .sense_source 0x5450 : AT(ram_load+0x5450) { *(.sense_source) } > CODE
    .sense_timing 0x5490 : AT(ram_load+0x5490) { *(.sense_timing) *(.spi_start_impl) } > CODE
    .sense_run 0x5598 : AT(ram_load+0x5598) { *(.sense_run) } > CODE
    .aux_a 0x5684 : AT(ram_load+0x5684) { *(.aux_a) } > CODE
    .aux_b 0x56c0 : AT(ram_load+0x56c0) { *(.aux_b) } > CODE
    .wake_config 0x56f4 : AT(ram_load+0x56f4) { *(.wake_config) } > CODE
    .init_aux 0x5780 : AT(ram_load+0x5780) { *(.init_aux) *(.recovery_check) } > CODE
    .reset_mask 0x5828 : AT(ram_load+0x5828) { *(.reset_mask) } > CODE
    .prepare_capture 0x584c : AT(ram_load+0x584c) { *(.prepare_capture) } > CODE
    .configure_resampler 0x588c : AT(ram_load+0x588c) { *(.configure_resampler) *(.pll_wait_lock_impl) } > CODE
    .configure_capture 0x59e4 : AT(ram_load+0x59e4) { *(.configure_capture) *(.device_report) } > CODE
    .load_resampler 0x5b18 : AT(ram_load+0x5b18) { *(.load_resampler) } > CODE
    .capture_setup 0x5bb0 : AT(ram_load+0x5bb0) { *(.capture_setup) *(.reprime) } > CODE
    .clear_state_four 0x5bf4 : AT(ram_load+0x5bf4) { *(.clear_state_four) } > CODE
    .capture_event 0x5c04 : AT(ram_load+0x5c04) { *(.capture_event) *(.event_dispatch) } > CODE
    .stream_event 0x5cf0 : AT(ram_load+0x5cf0) { *(.stream_event) *(.spi_bit_helper) } > CODE
    .serial_ack 0x5d70 : AT(ram_load+0x5d70) { *(.serial_ack) } > CODE
    .spi_clock 0x5d8c : AT(ram_load+0x5d8c) { *(.spi_clock) } > CODE
    .spi_enable 0x5df4 : AT(ram_load+0x5df4) { *(.spi_enable) } > CODE
    .spi_bit2 0x5e40 : AT(ram_load+0x5e40) { *(.spi_bit2) } > CODE
    .spi_bit3 0x5e8c : AT(ram_load+0x5e8c) { *(.spi_bit3) } > CODE
    .spi_bit4 0x5ed8 : AT(ram_load+0x5ed8) { *(.spi_bit4) } > CODE
    .spi_width 0x5f0c : AT(ram_load+0x5f0c) { *(.spi_width) } > CODE
    .spi_transfer_gate 0x5f4c : AT(ram_load+0x5f4c) { *(.spi_transfer_gate) } > CODE
    .split_channels 0x5fa0 : AT(ram_load+0x5fa0) { *(.split_channels) } > CODE
    .fill_pattern 0x6054 : AT(ram_load+0x6054) { *(.fill_pattern) } > CODE
    .convert_payload 0x6084 : AT(ram_load+0x6084) { *(.convert_payload) } > CODE
    .is_silence 0x60c8 : AT(ram_load+0x60c8) { *(.is_silence) } > CODE
    .ring_update 0x611c : AT(ram_load+0x611c) { *(.ring_update) *(.helpers) *(.deferred) *(.rodata*) *(.srodata*) } > CODE
    .begin_play 0x645c : AT(ram_load+0x645c) { *(.begin_play) } > CODE
    .submit_packet 0x6544 : AT(ram_load+0x6544) { *(.submit_packet) } > CODE
    .capture_packet 0x6690 : AT(ram_load+0x6690) { *(.capture_packet) *(.refresh_body) *(.arm_playback) *(.event_defaults_impl) } > CODE
    .receive7 0x67c8 : AT(ram_load+0x67c8) { *(.receive7) *(.play_helpers) *(.led_preview) } > CODE
    .receive5 0x6c68 : AT(ram_load+0x6c68) { *(.receive5) *(.vendor_request) } > CODE
    .standard_setup 0x6dd0 : AT(ram_load+0x6dd0) { *(.standard_setup) *(.service_body) *(.get_descriptor) *(.enum_reply) *(.play_alt) *(.capture_alt) } > CODE
    .dispatch_setup 0x746c : AT(ram_load+0x746c) { *(.dispatch_setup) *(.profile_caps) } > CODE
    .ep0_next 0x7534 : AT(ram_load+0x7534) { *(.ep0_next) } > CODE
    .ep0_idle 0x759c : AT(ram_load+0x759c) { *(.ep0_idle) *(.pad_config) } > CODE
    .fifo_read 0x76c8 : AT(ram_load+0x76c8) { *(.fifo_read) } > CODE
    .fifo_write 0x7744 : AT(ram_load+0x7744) { *(.fifo_write) } > CODE
    .phy_bit28 0x77b4 : AT(ram_load+0x77b4) { *(.phy_bit28) } > CODE
    .phy_field7 0x77e8 : AT(ram_load+0x77e8) { *(.phy_field7) } > CODE
    .phy_field9 0x7800 : AT(ram_load+0x7800) { *(.phy_field9) } > CODE
    .phy_bit7 0x7818 : AT(ram_load+0x7818) { *(.phy_bit7) } > CODE
    .phy_bit3 0x784c : AT(ram_load+0x784c) { *(.phy_bit3) } > CODE
    .phy_suspend 0x7880 : AT(ram_load+0x7880) { *(.phy_suspend) } > CODE
    .rx_pending 0x78b4 : AT(ram_load+0x78b4) { *(.rx_pending) } > CODE
    .tx_mask_write 0x78c0 : AT(ram_load+0x78c0) { *(.tx_mask_write) } > CODE
    .tx_mask_read 0x78d0 : AT(ram_load+0x78d0) { *(.tx_mask_read) } > CODE
    .rx_mask_write 0x78dc : AT(ram_load+0x78dc) { *(.rx_mask_write) } > CODE
    .rx_mask_read 0x78ec : AT(ram_load+0x78ec) { *(.rx_mask_read) } > CODE
    .bus_mask_write 0x78f8 : AT(ram_load+0x78f8) { *(.bus_mask_write) } > CODE
    .bus_mask_read 0x790c : AT(ram_load+0x790c) { *(.bus_mask_read) } > CODE
    .bus_pending 0x7918 : AT(ram_load+0x7918) { *(.bus_pending) } > CODE
    .select_ep 0x7924 : AT(ram_load+0x7924) { *(.select_ep) } > CODE
    .ep0_command 0x7948 : AT(ram_load+0x7948) { *(.ep0_command) } > CODE
    .ep0_status 0x7958 : AT(ram_load+0x7958) { *(.ep0_status) } > CODE
    .tx_command 0x7964 : AT(ram_load+0x7964) { *(.tx_command) } > CODE
    .tx_status 0x7974 : AT(ram_load+0x7974) { *(.tx_status) } > CODE
    .rx_command 0x7980 : AT(ram_load+0x7980) { *(.rx_command) } > CODE
    .rx_status 0x7990 : AT(ram_load+0x7990) { *(.rx_status) } > CODE
    .rx_count 0x799c : AT(ram_load+0x799c) { *(.rx_count) } > CODE
    .rx_interval 0x79a8 : AT(ram_load+0x79a8) { *(.rx_interval) } > CODE
    .fifo_size 0x79b4 : AT(ram_load+0x79b4) { *(.fifo_size) } > CODE
    .tx_size_read 0x79cc : AT(ram_load+0x79cc) { *(.tx_size_read) } > CODE
    .rx_size_set 0x79d8 : AT(ram_load+0x79d8) { *(.rx_size_set) } > CODE
    .rx_size_read 0x79ec : AT(ram_load+0x79ec) { *(.rx_size_read) } > CODE
    .fifo_address 0x79f8 : AT(ram_load+0x79f8) { *(.fifo_address) } > CODE
    .tx_addr_read 0x7a08 : AT(ram_load+0x7a08) { *(.tx_addr_read) } > CODE
    .rx_addr_set 0x7a14 : AT(ram_load+0x7a14) { *(.rx_addr_set) } > CODE
    .clear_rx_flag 0x7a24 : AT(ram_load+0x7a24) { *(.clear_rx_flag) } > CODE
    .queue_capture 0x7a64 : AT(ram_load+0x7a64) { *(.queue_capture) *(.rx_flag_body) } > CODE
    .prime_capture 0x7abc : AT(ram_load+0x7abc) { *(.prime_capture) } > CODE
    .stop_capture_ep 0x7b34 : AT(ram_load+0x7b34) { *(.stop_capture_ep) } > CODE
    .pulse_resume 0x7b94 : AT(ram_load+0x7b94) { *(.pulse_resume) } > CODE
    .send_pair 0x7bd8 : AT(ram_load+0x7bd8) { *(.send_pair) } > CODE
    .send_block 0x7bf4 : AT(ram_load+0x7bf4) { *(.send_block) } > CODE
    .send_report 0x7c0c : AT(ram_load+0x7c0c) { *(.send_report) } > CODE
    .send_feedback 0x7c24 : AT(ram_load+0x7c24) { *(.send_feedback) } > CODE
    .refresh_feedback 0x7c70 : AT(ram_load+0x7c70) { *(.refresh_feedback) *(.pm_detach) } > CODE
    .capture_dma 0x7cc8 : AT(ram_load+0x7cc8) { *(.capture_dma) } > CODE
    .endpoint_dma 0x7dac : AT(ram_load+0x7dac) { *(.endpoint_dma) *(.in_helper) *(.key_match) } > CODE
    .finish_in 0x7f74 : AT(ram_load+0x7f74) { *(.finish_in) } > CODE
    .finish_out 0x7fb8 : AT(ram_load+0x7fb8) { *(.finish_out) } > CODE
    .usb_disconnect 0x81dc : AT(ram_load+0x81dc) { *(.usb_disconnect) } > CODE
    .usb_connect 0x81fc : AT(ram_load+0x81fc) { *(.usb_connect) } > CODE
    .usb_start 0x8220 : AT(ram_load+0x8220) { *(.usb_start) *(.mono_body) } > CODE
    .usb_entry 0x82ec : AT(ram_load+0x82ec) { *(.usb_entry) } > CODE
    .usb_irq 0x82fc : AT(ram_load+0x82fc) { *(.usb_irq) *(.set_current) } > CODE
    .process_audio_report 0x8560 : AT(ram_load+0x8560) { *(.process_audio_report) } > CODE
    .set_audio 0x8670 : AT(ram_load+0x8670) { *(.set_audio) } > CODE
    .update_band 0x89c8 : AT(ram_load+0x89c8) { *(.update_band) *(.set_levels) } > CODE
    .get_audio 0x8bc8 : AT(ram_load+0x8bc8) { *(.get_audio) *(.mode_identity) *(.adjust_levels) *(.restart_audio) } > CODE
    .read_band 0x8e20 : AT(ram_load+0x8e20) { *(.read_band) } > CODE
    .prepare_sleep 0x8f3c : AT(ram_load+0x8f3c) { *(.prepare_sleep) } > CODE
    .enter_sleep 0x8fb4 : AT(ram_load+0x8fb4) { *(.enter_sleep) *(.sense_irq) } > CODE
    .leave_sleep 0x900c : AT(ram_load+0x900c) { *(.leave_sleep) } > CODE
    .clear_divider 0x9068 : AT(ram_load+0x9068) { *(.clear_divider) } > CODE
    .apply_levels 0x9078 : AT(ram_load+0x9078) { *(.apply_levels) } > CODE
    .mono_filter 0x909c : AT(ram_load+0x909c) { *(.mono_filter) *(.start_timer_body) *(.bank_put) *(.bank_state) } > CODE
    .stereo_filter 0x9150 : AT(ram_load+0x9150) { *(.stereo_filter) *(.data_dispatch) } > CODE
    .port_a_irq 0x927c : AT(ram_load+0x927c) { *(.port_a_irq) } > CODE
    .port_b_irq 0x92b8 : AT(ram_load+0x92b8) { *(.port_b_irq) } > CODE
    .align 0x48018c16 : { FILL(0); . += 10; } > FLASH
    .data 0x100000 : AT(data_load) { data_start = .; *(.initdata) } > SRAM
    .bss 0x1064b0 (NOLOAD) : { bss_start = .; . += 0x1bae0; bss_end = .; } > SRAM
    .pcm_queue 0x123000 (NOLOAD) : AT(0x123000) { *(.pcm_queue) } > SRAM
    ASSERT(. <= 0x12f800,"PCM queue overlaps DSP state")
    .vip_ram 0x12f800 (NOLOAD) : AT(0x12f800) { *(.vip_ram) } > SRAM
    ASSERT(. <= 0x132000,"DSP state overlaps stack margin")
    .tail 0x4801f0d0 : { *(.tail) } > FLASH
    .unexpected : { *(.text*) *(.data*) *(.bss*) *(.sdata*) *(.sbss*) *(COMMON) } > SRAM
    ASSERT(SIZEOF(.unexpected)==0,"unexpected orphan code or data")
    ASSERT(SIZEOF(.vectors)==172,"wrong vector count")
    ASSERT(SIZEOF(.data)==0x64b0,"data image changed")
    ASSERT(bss_end==0x121f90,"BSS overlaps reserved memory")
    ASSERT(ring_update==0x611c && output_dma==0x12ec,"RAM ABI mismatch")
    ASSERT(relocate==0x48006940 && enable_irqs==0x480068fc,"startup ABI mismatch")
    ASSERT(application_tick==0x428 && dma_irq==0x13ac,"dispatch ABI")
    ASSERT(usb_entry==0x82ec && usb_irq==0x82fc,"USB ABI")
    ASSERT(dma_channel==0x48006890 && dma_mask==0x480068c0,"DMA driver ABI")
    /DISCARD/ : { *(.comment*) *(.note*) *(.eh_frame*) }
}

ASSERT(poll_board==0x1188,"poll ABI")

ASSERT(control_a==0x4800501c,"control_a ABI")
ASSERT(control_b==0x48006264,"control_b ABI")

ASSERT(play_event4==0x10a8,"play_event4 ABI")
ASSERT(play_event8==0x10cc,"play_event8 ABI")
ASSERT(capture_event8==0x1084,"capture_event8 ABI")
ASSERT(capture_event4==0x1060,"capture_event4 ABI")
ASSERT(sync_streams==0xffc,"sync_streams ABI")
ASSERT(check_output==0x1030,"check_output ABI")
ASSERT(dac_clock==0x48001640,"dac_clock ABI")
ASSERT(pcm_init==0x480026bc,"pcm_init ABI")
ASSERT(dsd_init==0x480028c0,"dsd_init ABI")
ASSERT(dac_init==0x48002a04,"dac_init ABI")
ASSERT(i2c_prepare==0x48002cbc,"i2c_prepare ABI")
ASSERT(i2c_clock==0x48007f90,"i2c_clock ABI")
ASSERT(i2c_rate==0x48007fdc,"i2c_rate ABI")
ASSERT(i2c_byte==0x48008014,"i2c_byte ABI")
ASSERT(i2c_data==0x48008060,"i2c_data ABI")
ASSERT(dac_write==0x0,"dac_write ABI")
ASSERT(dac_read==0x60,"dac_read ABI")
ASSERT(application_init==0xf4,"application_init ABI")
ASSERT(i2c_start==0x4d6c,"i2c_start ABI")
ASSERT(i2c_read==0x4dc4,"i2c_read ABI")
ASSERT(i2c_send==0x4e24,"i2c_send ABI")
ASSERT(i2c_receive==0x4e68,"i2c_receive ABI")
ASSERT(i2c_stop==0x4eb4,"i2c_stop ABI")
ASSERT(ep0_next==0x7534,"ep0_next ABI")
ASSERT(ep0_idle==0x759c,"ep0_idle ABI")
ASSERT(fifo_read==0x76c8,"fifo_read ABI")
ASSERT(fifo_write==0x7744,"fifo_write ABI")
ASSERT(send_feedback==0x7c24,"send_feedback ABI")
ASSERT(submit_packet==0x6544,"packet ABI")
ASSERT(change_filter==0x48002b70 && set_pcm_gain==0x48002ab8 && set_dsd_gain==0x48002af8,"gain ABI")
ASSERT(class_v1==0x2bf4 && class_v2==0x33d4,"class ABI")
ASSERT(pcm_format==0x480019c0,"pcm_format ABI")
ASSERT(dsd_format==0x48001e98,"dsd_format ABI")
ASSERT(pcm_a==0x480021ac,"pcm_a ABI")
ASSERT(pcm_b==0x480021d4,"pcm_b ABI")
ASSERT(pcm_gain==0x480021fc,"pcm_gain ABI")
ASSERT(filter_load==0x4800222c,"filter_load ABI")
ASSERT(dsd_setup==0x480023d0,"dsd_setup ABI")
ASSERT(output_setup==0x48002408,"output_setup ABI")
ASSERT(dsd_a==0x48002468,"dsd_a ABI")
ASSERT(dsd_b==0x48002490,"dsd_b ABI")
ASSERT(dsd_gain==0x480024b8,"dsd_gain ABI")
ASSERT(pcm_finish==0x48002628,"pcm_finish ABI")
ASSERT(volume_code==0x48007f10,"volume_code ABI")
ASSERT(endpoint_dma==0x7dac,"endpoint_dma ABI")
ASSERT(finish_in==0x7f74,"finish_in ABI")
ASSERT(finish_out==0x7fb8,"finish_out ABI")

ASSERT(output_mode==0x48001f74,"output_mode ABI")
ASSERT(power_down==0x480024e8,"power_down ABI")
ASSERT(deep_power_down==0x48002588,"deep_power_down ABI")
ASSERT(codec_power==0x48002a38,"codec_power ABI")
ASSERT(codec_pin35==0x48002a68,"codec_pin35 ABI")
ASSERT(codec_pin34==0x48002a88,"codec_pin34 ABI")
ASSERT(init_capture==0x48002d94,"init_capture ABI")
ASSERT(clear_capture==0x48002dc8,"clear_capture ABI")
ASSERT(init_bus==0x48002dfc,"init_bus ABI")
ASSERT(init_control==0x48002e0c,"init_control ABI")
ASSERT(activate_input==0x48002e38,"activate_input ABI")
ASSERT(pin_enable==0x4800412c,"pin_enable ABI")
ASSERT(program_dma==0x480067d8,"program_dma ABI")
ASSERT(capture_on==0x48007420,"capture_on ABI")
ASSERT(capture_off==0x48007430,"capture_off ABI")
ASSERT(pad_direction==0x48007f40,"pad_direction ABI")
ASSERT(bias_pad==0x48007f64,"bias_pad ABI")
ASSERT(service_capture==0xd0c,"service_capture ABI")
ASSERT(select_pad==0x4cac,"select_pad ABI")
ASSERT(read_adc==0x4f58,"read_adc ABI")
ASSERT(capture_setup==0x5bb0,"capture_setup ABI")
ASSERT(capture_event==0x5c04,"capture_event ABI")
ASSERT(standard_setup==0x6dd0,"standard_setup ABI")
ASSERT(queue_capture==0x7a64,"queue_capture ABI")
ASSERT(prime_capture==0x7abc,"prime_capture ABI")
ASSERT(capture_dma==0x7cc8,"capture_dma ABI")

body32 = port_a_irq;
body36 = key_ack;
body23 = serial_ack;
ASSERT(SIZEOF(.irq_frames)==0xb48,"IRQ frame extent")

ASSERT(ep0_command==0x7948,"ep0_command ABI")

ASSERT(ep0_status==0x7958,"ep0_status ABI")

ASSERT(tx_command==0x7964,"tx_command ABI")

ASSERT(tx_status==0x7974,"tx_status ABI")

ASSERT(rx_command==0x7980,"rx_command ABI")

ASSERT(rx_status==0x7990,"rx_status ABI")

ASSERT(rx_count==0x799c,"rx_count ABI")

ASSERT(rx_interval==0x79a8,"rx_interval ABI")

ASSERT(fifo_size==0x79b4,"fifo_size ABI")

ASSERT(tx_size_read==0x79cc,"tx_size_read ABI")

ASSERT(rx_size_set==0x79d8,"rx_size_set ABI")

ASSERT(rx_size_read==0x79ec,"rx_size_read ABI")

ASSERT(fifo_address==0x79f8,"fifo_address ABI")

ASSERT(tx_addr_read==0x7a08,"tx_addr_read ABI")

ASSERT(rx_addr_set==0x7a14,"rx_addr_set ABI")

ASSERT(clear_rx_flag==0x7a24,"clear_rx_flag ABI")

ASSERT(stop_capture_ep==0x7b34,"stop_capture_ep ABI")

ASSERT(pulse_resume==0x7b94,"pulse_resume ABI")

ASSERT(send_pair==0x7bd8,"send_pair ABI")

ASSERT(send_block==0x7bf4,"send_block ABI")

ASSERT(send_report==0x7c0c,"send_report ABI")
ASSERT(power_status==0x48008d04,"power_status ABI")
ASSERT(tx_interrupts==0x48008d10,"tx_interrupts ABI")
ASSERT(selected_ep==0x48008d1c,"selected_ep ABI")
ASSERT(test_mode==0x48008d28,"test_mode ABI")
ASSERT(rx_target==0x48008d3c,"rx_target ABI")
ASSERT(tx_max==0x48008d48,"tx_max ABI")
ASSERT(rx_max==0x48008d5c,"rx_max ABI")
ASSERT(receive_samples==0x48008d84,"receive_samples ABI")
ASSERT(endpoint_record==0x48008e44,"endpoint_record ABI")
ASSERT(size_code==0x48008e5c,"size_code ABI")
ASSERT(clear_control_buffer==0x48008ee8,"clear_control_buffer ABI")
ASSERT(clear_state_four==0x5bf4,"clear_state_four ABI")

ASSERT(schedule_timer==0x4800665c && timer_irq==0x48006688,"timer ABI")
ASSERT(machine_trap==0x480066c0 && SIZEOF(.common_vector)==0x154,"trap ABI")
ASSERT(default_bands==0x480015b0,"default_bands ABI")
ASSERT(codec_status==0x48002b38,"codec_status ABI")
ASSERT(shutdown_pair==0x48002b40,"shutdown_pair ABI")
ASSERT(bind_codec==0x48002d1c,"bind_codec ABI")
ASSERT(load_levels==0x10f0,"load_levels ABI")
ASSERT(setup_input15==0x112c,"setup_input15 ABI")
ASSERT(descriptors_full==0x48004554,"descriptors_full ABI")
ASSERT(build_playback==0x48005468,"build_playback ABI")
ASSERT(build_duplex==0x4800596c,"build_duplex ABI")
ASSERT(build_hid==0x48006080,"build_hid ABI")
ASSERT(descriptors_high==0x48006150,"descriptors_high ABI")
ASSERT(adc_gates==0x48006a60,"adc_gates ABI")
ASSERT(analog_gate==0x48006a98,"analog_gate ABI")
ASSERT(adc_clock_gate==0x48006abc,"adc_clock_gate ABI")
ASSERT(adc_divider==0x48006ae4,"adc_divider ABI")
ASSERT(adc_rates==0x48006bbc,"adc_rates ABI")
ASSERT(adc_port==0x48006c74,"adc_port ABI")
ASSERT(adc_mask==0x48006c8c,"adc_mask ABI")
ASSERT(adc_threshold==0x48006ce0,"adc_threshold ABI")
ASSERT(adc_run==0x48006d0c,"adc_run ABI")
ASSERT(adc_options==0x48006d20,"adc_options ABI")
ASSERT(adc_route==0x48006d84,"adc_route ABI")
ASSERT(load_capture_hw==0x48006e98,"load_capture_hw ABI")
ASSERT(disable_capture==0x4800720c,"disable_capture ABI")
ASSERT(spi_byte==0x48001074,"spi_byte ABI")
ASSERT(quad_enable==0x48001094,"quad_enable ABI")
ASSERT(flash_init==0x480012e4,"flash_init ABI")
ASSERT(flash_timing==0x48001368,"flash_timing ABI")
ASSERT(biquad==0x48008f00,"biquad ABI")
ASSERT(convert_payload==0x6084,"convert_payload ABI")
ASSERT(is_silence==0x60c8,"is_silence ABI")
ASSERT(stream_event==0x5cf0,"stream_event ABI")
ASSERT(serial_ack==0x5d70,"serial_ack ABI")
ASSERT(spi_clock==0x5d8c,"spi_clock ABI")
ASSERT(spi_enable==0x5df4,"spi_enable ABI")
ASSERT(spi_bit2==0x5e40,"spi_bit2 ABI")
ASSERT(spi_bit3==0x5e8c,"spi_bit3 ABI")
ASSERT(spi_bit4==0x5ed8,"spi_bit4 ABI")
ASSERT(spi_width==0x5f0c,"spi_width ABI")
ASSERT(spi_transfer_gate==0x5f4c,"spi_transfer_gate ABI")
ASSERT(split_channels==0x5fa0,"split_channels ABI")
ASSERT(fill_pattern==0x6054,"fill_pattern ABI")
ASSERT(usb_disconnect==0x81dc,"usb_disconnect ABI")
ASSERT(usb_connect==0x81fc,"usb_connect ABI")
ASSERT(usb_start==0x8220,"usb_start ABI")
ASSERT(usb_clocks==0x48008b8c,"usb_clocks ABI")
ASSERT(phy_bit0==0x48008bbc,"phy_bit0 ABI")
ASSERT(phy_bit2==0x48008bf0,"phy_bit2 ABI")
ASSERT(phy_bit1==0x48008c24,"phy_bit1 ABI")
ASSERT(usb_attach==0x48008c84,"usb_attach ABI")
ASSERT(phy_bit28==0x77b4,"phy_bit28 ABI")
ASSERT(phy_field7==0x77e8,"phy_field7 ABI")
ASSERT(phy_field9==0x7800,"phy_field9 ABI")
ASSERT(phy_bit7==0x7818,"phy_bit7 ABI")
ASSERT(phy_bit3==0x784c,"phy_bit3 ABI")
ASSERT(phy_suspend==0x7880,"phy_suspend ABI")
ASSERT(rx_pending==0x78b4,"rx_pending ABI")
ASSERT(tx_mask_write==0x78c0,"tx_mask_write ABI")
ASSERT(tx_mask_read==0x78d0,"tx_mask_read ABI")
ASSERT(rx_mask_write==0x78dc,"rx_mask_write ABI")
ASSERT(rx_mask_read==0x78ec,"rx_mask_read ABI")
ASSERT(bus_mask_write==0x78f8,"bus_mask_write ABI")
ASSERT(bus_mask_read==0x790c,"bus_mask_read ABI")
ASSERT(bus_pending==0x7918,"bus_pending ABI")
ASSERT(receive5==0x6c68,"receive5 ABI")
ASSERT(begin_play==0x645c,"begin_play ABI")
ASSERT(capture_packet==0x6690,"capture_packet ABI")
ASSERT(receive7==0x67c8,"receive7 ABI")
ASSERT(apply_levels==0x9078,"apply_levels ABI")
ASSERT(mono_filter==0x909c,"mono_filter ABI")
ASSERT(stereo_filter==0x9150,"stereo_filter ABI")
ASSERT(port_a_irq==0x927c,"port_a_irq ABI")
ASSERT(port_b_irq==0x92b8,"port_b_irq ABI")
ASSERT(enable_eq==0x1554,"enable_eq ABI")
ASSERT(eq_enabled==0x155c,"eq_enabled ABI")
ASSERT(run_band==0x1564,"run_band ABI")
ASSERT(process_bands==0x157c,"process_bands ABI")
ASSERT(capture_reset_hw==0x48008a3c,"capture_reset_hw ABI")
ASSERT(spi_status8==0x48008a50,"spi_status8 ABI")
ASSERT(spi_ready==0x48008a78,"spi_ready ABI")
ASSERT(spi_send==0x48008aa0,"spi_send ABI")
ASSERT(reset_bus==0x48008ad4,"reset_bus ABI")
ASSERT(init_play==0x468,"init_play ABI")
ASSERT(reset_play==0x4b0,"reset_play ABI")
ASSERT(service_feedback==0xd88,"service_feedback ABI")
ASSERT(check_sample_event==0xe5c,"check_sample_event ABI")
ASSERT(no_event==0xec4,"no_event ABI")
ASSERT(reconnect==0xec8,"reconnect ABI")
ASSERT(no_profile==0xefc,"no_profile ABI")
ASSERT(set_profile==0xf00,"set_profile ABI")
ASSERT(init_settings==0xf04,"init_settings ABI")
ASSERT(poll_control==0xf74,"poll_control ABI")
ASSERT(init_audio==0x2858,"init_audio ABI")
ASSERT(start_timer==0x28a8,"start_timer ABI")
ASSERT(service_play==0x868,"service_play ABI")
ASSERT(check_play==0xaac,"check_play ABI")
ASSERT(service_bus==0xbbc,"service_bus ABI")

ASSERT(early_board==0x4d0,"early_board ABI")
ASSERT(bus_divider==0x530,"bus_divider ABI")
ASSERT(wake_mask==0x48008840,"wake_mask ABI")
ASSERT(wake_line==0x48008864,"wake_line ABI")
ASSERT(aux_route==0x48008890,"aux_route ABI")
ASSERT(enable_pll==0x4260,"enable_pll ABI")
ASSERT(core_divider==0x42ac,"core_divider ABI")
ASSERT(bypass_clock==0x42e8,"bypass_clock ABI")
ASSERT(clock_mask==0x42f4,"clock_mask ABI")
ASSERT(power_a==0x4314,"power_a ABI")
ASSERT(power_b==0x4330,"power_b ABI")
ASSERT(power_c==0x4350,"power_c ABI")
ASSERT(power_all==0x436c,"power_all ABI")
ASSERT(sleep_gates==0x43a8,"sleep_gates ABI")
ASSERT(aux_a==0x5684,"aux_a ABI")
ASSERT(aux_b==0x56c0,"aux_b ABI")
ASSERT(reset_mask==0x5828,"reset_mask ABI")
ASSERT(prepare_sleep==0x8f3c,"prepare_sleep ABI")
ASSERT(enter_sleep==0x8fb4,"enter_sleep ABI")
ASSERT(leave_sleep==0x900c,"leave_sleep ABI")
ASSERT(clear_divider==0x9068,"clear_divider ABI")
ASSERT(schedule_gain==0x28e4,"schedule_gain ABI")

ASSERT(record_dma==0x480088cc,"record_dma ABI")
ASSERT(copy_dma==0x48008958,"copy_dma ABI")
ASSERT(transmit_a==0x2f68,"transmit_a ABI")

ASSERT(transmit_b==0x3870,"transmit_b ABI")
ASSERT(idle_audio==0x48002e54,"idle_audio ABI")
ASSERT(blink_led==0x48002fa4,"blink_led ABI")
ASSERT(configure_play==0x5ec,"configure_play ABI")
ASSERT(request_reset==0x654,"request_reset ABI")
ASSERT(init_input==0x674,"init_input ABI")
ASSERT(input_alt==0x690,"input_alt ABI")
ASSERT(input_clear==0x6ac,"input_clear ABI")
ASSERT(process_audio==0x6c8,"process_audio ABI")
ASSERT(pwm_pin==0x48004150,"pwm_pin ABI")
ASSERT(rgb_write==0x48004250,"rgb_write ABI")
ASSERT(pwm7==0x480042e4,"pwm7 ABI")
ASSERT(input_enable==0x48004300,"input_enable ABI")
ASSERT(default_controls==0x48004360,"default_controls ABI")
ASSERT(init_ports==0x480043e0,"init_ports ABI")
ASSERT(scan_tick==0x237c,"scan_tick ABI")
ASSERT(route_key==0x238c,"route_key ABI")
ASSERT(key_ack==0x23f8,"key_ack ABI")
ASSERT(key_init==0x242c,"key_init ABI")
ASSERT(key_bind==0x2494,"key_bind ABI")
ASSERT(key_event==0x249c,"key_event ABI")
ASSERT(key_scan==0x24a4,"key_scan ABI")
ASSERT(key_add==0x27a4,"key_add ABI")
ASSERT(key_remove==0x27cc,"key_remove ABI")
ASSERT(scan_list==0x27fc,"scan_list ABI")
ASSERT(key_timer==0x281c,"key_timer ABI")
ASSERT(body8==0x292c,"body8 ABI")
ASSERT(body11==0x29d0,"body11 ABI")
ASSERT(body9==0x2a04,"body9 ABI")
ASSERT(body10==0x2be8,"body10 ABI")
ASSERT(pll_rate==0x407c,"pll_rate ABI")
ASSERT(pll_frequency==0x4118,"pll_frequency ABI")
ASSERT(core_frequency==0x41b0,"core_frequency ABI")
ASSERT(delay_ms==0x533c,"delay_ms ABI")
ASSERT(delay_ticks==0x5374,"delay_ticks ABI")
ASSERT(level_value==0x48008fb4,"level_value ABI")
ASSERT(select_clock==0x48009358,"select_clock ABI")
ASSERT(configure_tx==0x4800939c,"configure_tx ABI")
ASSERT(configure_rx==0x480096d0,"configure_rx ABI")
ASSERT(write_divider==0x48009814,"write_divider ABI")
ASSERT(port_format==0x48009840,"port_format ABI")
ASSERT(port_flags==0x48009870,"port_flags ABI")
ASSERT(port_pads==0x4800989c,"port_pads ABI")
ASSERT(port_route==0x480098e0,"port_route ABI")
ASSERT(open_port==0x48009910,"open_port ABI")
ASSERT(serial_divider==0x480099b8,"serial_divider ABI")
ASSERT(port_on==0x48009a2c,"port_on ABI")
ASSERT(subtract_double==0x4800c048,"subtract_double ABI")
ASSERT(add_double==0x4800c04e,"add_double ABI")
ASSERT(multiply_double==0x4800c280,"multiply_double ABI")
ASSERT(divide_double==0x4800c51c,"divide_double ABI")
ASSERT(widen_float==0x4800c920,"widen_float ABI")
ASSERT(double_to_int==0x4800c97e,"double_to_int ABI")
ASSERT(double_to_count==0x4800c9e4,"double_to_count ABI")
ASSERT(int_to_double==0x4800ca4c,"int_to_double ABI")
ASSERT(count_to_double==0x4800cac4,"count_to_double ABI")
ASSERT(greater_double==0x4800cb1c,"greater_double ABI")
ASSERT(less_double==0x4800cb20,"less_double ABI")
ASSERT(unordered_double==0x4800cbb0,"unordered_double ABI")
ASSERT(leading_zeroes==0x4800cbd8,"leading_zeroes ABI")
ASSERT(gain_fraction==0x174c,"gain_fraction ABI")
ASSERT(q_fraction==0x1764,"q_fraction ABI")
ASSERT(design_filter==0x1784,"design_filter ABI")
ASSERT(design_band==0x1ecc,"design_band ABI")
ASSERT(apply_setting==0x20d8,"apply_setting ABI")
ASSERT(init_multiplier==0x4574,"init_multiplier ABI")

ASSERT(adc_active==0x480072bc,"adc_active ABI")
ASSERT(setup_sense==0x480072d8,"setup_sense ABI")
ASSERT(adc_setup==0x48007398,"adc_setup ABI")
ASSERT(sense_gates==0x4800744c,"sense_gates ABI")
ASSERT(sense_power==0x48007484,"sense_power ABI")
ASSERT(sense_bias==0x480074a8,"sense_bias ABI")
ASSERT(sense_gate==0x480074cc,"sense_gate ABI")
ASSERT(sense_divider==0x480074f4,"sense_divider ABI")
ASSERT(sense_rate==0x480075e0,"sense_rate ABI")
ASSERT(sense_active==0x48007640,"sense_active ABI")
ASSERT(idle_input==0x4fd0,"idle_input ABI")
ASSERT(input_timer==0x4fd4,"input_timer ABI")
ASSERT(resume_input==0x4ff4,"resume_input ABI")
ASSERT(pause_input==0x50a4,"pause_input ABI")
ASSERT(poll_input==0x5150,"poll_input ABI")
ASSERT(sample_key==0x51c8,"sample_key ABI")
ASSERT(body3==0x525c,"body3 ABI")
ASSERT(sense_filter==0x53ac,"sense_filter ABI")
ASSERT(sense_option==0x53fc,"sense_option ABI")
ASSERT(sense_source==0x5450,"sense_source ABI")
ASSERT(sense_timing==0x5490,"sense_timing ABI")
ASSERT(sense_run==0x5598,"sense_run ABI")
ASSERT(pad_bit9==0x4c94,"pad_bit9 ABI")
ASSERT(pad_irq==0x4cc8,"pad_irq ABI")
ASSERT(pad_sleep==0x4d44,"pad_sleep ABI")
ASSERT(spi_start==0x4f00,"spi_start ABI")
ASSERT(clear_key==0x48009a68,"clear_key ABI")
ASSERT(angle_pair==0x4800a5cc,"angle_pair ABI")
ASSERT(square_root==0x4800a5f0,"square_root ABI")
ASSERT(root_bits==0x4800a6b4,"root_bits ABI")
ASSERT(math_error==0x4800a874,"math_error ABI")
ASSERT(scaled_error==0x4800a87a,"scaled_error ABI")
ASSERT(tiny_error==0x4800a8b4,"tiny_error ABI")
ASSERT(huge_error==0x4800a8c4,"huge_error ABI")
ASSERT(pole_error==0x4800a8d4,"pole_error ABI")
ASSERT(domain_error==0x4800a914,"domain_error ABI")
ASSERT(zero_check==0x4800a956,"zero_check ABI")
ASSERT(range_check==0x4800a980,"range_check ABI")
ASSERT(cosine==0x4800a9d0,"cosine ABI")
ASSERT(no_math_hook==0x4800aa7c,"no_math_hook ABI")
ASSERT(sine==0x4800aa80,"sine ABI")
ASSERT(cos_kernel==0x4800b000,"cos_kernel ABI")
ASSERT(sin_kernel==0x4800bc38,"sin_kernel ABI")
ASSERT(absolute_value==0x4800bda8,"absolute_value ABI")
ASSERT(round_down==0x4800bdb8,"round_down ABI")
ASSERT(scale_power==0x4800bf08,"scale_power ABI")
ASSERT(power_value==0x48009b60,"power_value ABI")
ASSERT(reduce_angle==0x4800ab30,"reduce_angle ABI")
ASSERT(reduce_large==0x4800b2c8,"reduce_large ABI")

__adddf3 = add_double;
__subdf3 = subtract_double;
__muldf3 = multiply_double;
__divdf3 = divide_double;
__floatsidf = int_to_double;
__floatunsidf = count_to_double;
__fixdfsi = double_to_int;
__fixunsdfsi = double_to_count;
__ltdf2 = less_double;
__ledf2 = less_double;
__gtdf2 = greater_double;
__gedf2 = greater_double;
__eqdf2 = less_double;
__nedf2 = less_double;
ASSERT(key_noop==0x48003138,"key_noop ABI")
ASSERT(key_touch==0x4800313c,"key_touch ABI")
ASSERT(key_touch_second==0x48003144,"key_touch_second ABI")
ASSERT(button_press==0x4800314c,"button_press ABI")
ASSERT(button_release==0x480031ec,"button_release ABI")
ASSERT(button_hold==0x4800346c,"button_hold ABI")
ASSERT(register_input==0x480034b8,"register_input ABI")
ASSERT(button_repeat==0x213c,"button_repeat ABI")
ASSERT(read_key_pin==0x2354,"read_key_pin ABI")
ASSERT(exception_handler==0x12e0,"exception_handler ABI")
ASSERT(wake_config==0x56f4,"wake_config ABI")
ASSERT(init_aux==0x5780,"init_aux ABI")
ASSERT(eq_enable==0x43c0,"eq_enable ABI")
ASSERT(eq_upload==0x43d8,"eq_upload ABI")
ASSERT(eq_defaults==0x4468,"eq_defaults ABI")
ASSERT(eq_mode==0x4800765c,"eq_mode ABI")
ASSERT(eq_depth==0x480076d0,"eq_depth ABI")
ASSERT(eq_bit4==0x48007708,"eq_bit4 ABI")
ASSERT(eq_gain==0x48007730,"eq_gain ABI")
ASSERT(eq_source==0x480077a8,"eq_source ABI")
ASSERT(eq_high==0x48007824,"eq_high ABI")
ASSERT(eq_low==0x48007848,"eq_low ABI")
ASSERT(eq_join==0x4800786c,"eq_join ABI")
ASSERT(eq_left==0x4800788c,"eq_left ABI")
ASSERT(eq_right==0x480078c4,"eq_right ABI")
ASSERT(eq_b==0x480078fc,"eq_b ABI")
ASSERT(eq_a==0x4800791c,"eq_a ABI")
ASSERT(eq_option==0x4800793c,"eq_option ABI")
ASSERT(input_gate==0x480079ac,"input_gate ABI")
ASSERT(input_channels==0x480079cc,"input_channels ABI")
ASSERT(input_run==0x48007a20,"input_run ABI")
ASSERT(input_width==0x48007a40,"input_width ABI")
ASSERT(input_field==0x48007a84,"input_field ABI")
ASSERT(input_switches==0x48007acc,"input_switches ABI")
ASSERT(eq_write==0x48007be4,"eq_write ABI")
ASSERT(input_level==0x48007c58,"input_level ABI")
ASSERT(program_serial==0x48007ca4,"program_serial ABI")
ASSERT(spi_wait_byte==0x48008088,"spi_wait_byte ABI")
ASSERT(panel_data==0x480080b0,"panel_data ABI")
ASSERT(panel_word==0x480080d4,"panel_word ABI")
ASSERT(panel_command==0x48008104,"panel_command ABI")
ASSERT(panel_window==0x48008128,"panel_window ABI")
ASSERT(panel_clear==0x48008240,"panel_clear ABI")
ASSERT(input_mode==0x48008290,"input_mode ABI")
ASSERT(input_parameters==0x48008620,"input_parameters ABI")
ASSERT(enable_input==0x48008698,"enable_input ABI")
ASSERT(prepare_capture==0x584c,"prepare_capture ABI")
ASSERT(configure_resampler==0x588c,"configure_resampler ABI")
ASSERT(configure_capture==0x59e4,"configure_capture ABI")
ASSERT(load_resampler==0x5b18,"load_resampler ABI")
ASSERT(pll_wait_lock==0x4270,"pll_wait_lock ABI")
ASSERT(ext_records==0x57c,"ext_records ABI")
ASSERT(capture_level==0x3e34,"capture_level ABI")
ASSERT(capture_pack==0x4028,"capture_pack ABI")
ASSERT(body21==0x4060,"body21 ABI")
ASSERT(dispatch_event==0x45cc,"dispatch_event ABI")
ASSERT(read_chunk==0x46f8,"read_chunk ABI")
ASSERT(event_defaults==0x477c,"event_defaults ABI")
ASSERT(init_events==0x47d0,"init_events ABI")
ASSERT(restore_controls==0x49a4,"restore_controls ABI")
ASSERT(store_controls==0x4a50,"store_controls ABI")
ASSERT(save_board==0x4afc,"save_board ABI")
ASSERT(load_board==0x4b8c,"load_board ABI")
ASSERT(poll_end==0x4c48,"poll_end ABI")
ASSERT(set_audio==0x8670,"set_audio ABI")
ASSERT(update_band==0x89c8,"update_band ABI")
ASSERT(get_audio==0x8bc8,"get_audio ABI")
ASSERT(read_band==0x8e20,"read_band ABI")

ASSERT(dispatch_setup==0x746c,"setup ABI")
ASSERT(process_audio_report==0x8560,"report ABI")
