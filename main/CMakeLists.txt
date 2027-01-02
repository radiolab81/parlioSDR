# Board-Auswahl (menuconfig): Ordner mit board.h
if(CONFIG_PARLIOSDR_BOARD_NANO)
    set(board_dir "../boards/nano")
elseif(CONFIG_PARLIOSDR_BOARD_WIFI6_DEV_KIT)
    set(board_dir "../boards/wifi6_dev_kit")
elseif(CONFIG_PARLIOSDR_BOARD_WIFI6_POE_ETH)
    set(board_dir "../boards/wifi6_poe_eth")
elseif(CONFIG_PARLIOSDR_BOARD_ETH)
    set(board_dir "../boards/eth")
elseif(CONFIG_PARLIOSDR_BOARD_WIFI6_DB)
    set(board_dir "../boards/wifi6_db")
elseif(CONFIG_PARLIOSDR_BOARD_WIFI6)
    set(board_dir "../boards/wifi6")
elseif(CONFIG_PARLIOSDR_BOARD_PICO)
    set(board_dir "../boards/pico")
elseif(CONFIG_PARLIOSDR_BOARD_CORE_DEV_KIT)
    set(board_dir "../boards/core_dev_kit")
elseif(CONFIG_PARLIOSDR_BOARD_CORE)
    set(board_dir "../boards/core")
elseif(CONFIG_PARLIOSDR_BOARD_OLIMEX_DEVKIT)
    set(board_dir "../boards/olimex_devkit")
elseif(CONFIG_PARLIOSDR_BOARD_OLIMEX_PC)
    set(board_dir "../boards/olimex_pc")
elseif(CONFIG_PARLIOSDR_BOARD_STAMP_P4X)
    set(board_dir "../boards/stamp_p4x")
elseif(CONFIG_PARLIOSDR_BOARD_CUSTOM)
    set(board_dir "../${CONFIG_PARLIOSDR_BOARD_DIR}")
else()
    set(board_dir "../boards/module_dev_kit")
endif()

# DAC-Auswahl (menuconfig): genau eine Datei aus ../dac
if(CONFIG_PARLIOSDR_DAC_R2R8)
    set(dac_src "../dac/r2r8/dac_r2r8.c")
elseif(CONFIG_PARLIOSDR_DAC_R2R10)
    set(dac_src "../dac/r2r10/dac_r2r10.c")
elseif(CONFIG_PARLIOSDR_DAC_GENERIC)
    set(dac_src "../dac/generic/dac_generic.c")
elseif(CONFIG_PARLIOSDR_DAC_CUSTOM)
    get_filename_component(dac_name "${CONFIG_PARLIOSDR_DAC_DIR}" NAME)    # dac/<name>/dac_<name>.c
    set(dac_src "../${CONFIG_PARLIOSDR_DAC_DIR}/dac_${dac_name}.c")
else()
    set(dac_src "../dac/ad9744/dac_ad9744.c")
endif()

idf_component_register(SRCS "main.c" "duc.c" "duc_proto.c" "sdr_dsp.c" "sdr_plan.c" "usb_net.c" "dac_out.c" ${dac_src}
                    INCLUDE_DIRS "." "../dac" ${board_dir}
                    REQUIRES esp_eth esp_netif esp_event nvs_flash esp_mm esp_driver_parlio esp_driver_gpio lwip driver ip101 esp_timer esp_hw_support)

# Software-DUC: DSP-Kern mit -O3 bauen, damit die Filterschleifen (Konstanten SDR_HB*_K) vollstaendig
# entrollt werden. Die Projektvorgabe ist sonst -Os (CONFIG_COMPILER_OPTIMIZATION_SIZE), was fuer
# die Mischer-/Filterschleifen deutlich zu langsam waere. Betrifft nur diese Datei.
set_source_files_properties(sdr_dsp.c PROPERTIES COMPILE_OPTIONS "-O3")
