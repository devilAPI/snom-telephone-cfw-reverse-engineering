# Symbol inventory of the stock modules

Generated from the modules in a pulled 10.1.64.17 rootfs. Functions are
listed with their section offsets (relocatable, image base 0). ARM
mapping symbols (`$a`, `$d`, `$t`) are omitted. The full lists can be
regenerated with `nm -n <module>.ko`.

## `bcmring_eth_sla.ko`

141 functions, 46 data objects.

```
00000000 ETH_PORT_MASK_SNOM_SWAP
00000000 cleanup_module
00000000 ethHw_exit2
00000000 ethHw_init2
00000000 init_module
00000024 ethHw_exit
0000002c ethHw_stg_stp_set
000000cc ethHw_stg_stp_get
00000120 ethHw_switch_control_get
000004c8 ethHw_switch_control_set
00000be4 ethHw_port_enable_set
00000d2c ethHw_port_enable_get
00000dc4 ethHw_mac_enable_set
00000eb4 ethHw_mac_enable_get
00000f34 ethHw_l2_addr_t_init
00000f84 ethHw_l2_search_start
00000fac ethHw_stat_clear
00001024 ethHw_port_phy_id_set
0000106c ethHw_port_phy_id_get
000010bc ethHw_switch_reset
0000112c ethHw_vlan_create
0000115c ethHw_port_untagged_vlan_set
00001210 ethHw_port_untagged_vlan_get
0000127c ethHw_port_untagged_priority_set
00001330 ethHw_port_untagged_priority_get
00001398 ethHw_vlan_mode_set
00001654 ethHw_vlan_mode_get
000017a8 ethHw_prio_init
000017e8 ethHw_prio_remap_enable_set
00001888 ethHw_prio_remap_enable_get
000018e8 ethHw_port_rate_egress_set
00001b5c ethHw_port_rate_egress_get
00001c08 ethHw_port_rate_ingress_set
00001ea0 ethHw_port_rate_ingress_get
00001f58 ethHw_rate_set
0000200c ethHw_rate_get
00002048 ethHw_l2_cache_addr_t_init
00002094 ethHw_l2_cache_size_get
000020e4 ethHw_mirror_mode_set
00002168 ethHw_mirror_mode_get
0000219c ethHw_mirror_to_set
00002230 ethHw_mirror_to_get
00002260 ethHw_mirror_ingress_set
0000230c ethHw_mirror_ingress_get
0000237c ethHw_mirror_egress_set
00002428 ethHw_mirror_egress_get
00002498 ethHw_mirror_filter_set
00002674 ethHw_mirror_filter_get
00002704 ethHw_mirror_div_set
0000280c ethHw_mirror_div_get
000028c4 ethHw_l2_age_timer_set
00002994 ethHw_l2_age_timer_get
000029c4 ethHw_port_frame_max_set
00002aa0 ethHw_port_frame_max_get
00002b1c ethHw_port_link_status_get
00002b8c ethHw_port_link_status_change_get
00002c20 ethHw_port_speed_get
00002ca0 ethHw_port_duplex_get
00002d10 ethHw_port_pause_get
00002da4 ethHw_cosq_mapping_set
00002e44 ethHw_cosq_mapping_get
00002e8c ethHw_cosq_sched_set
00002f90 ethHw_cosq_sched_get
0000302c ethHw_stat_snapshot_start
000030c8 ethHw_stat_snapshot_mode_set
00003148 ethHw_stat_snapshot_mode_get
0000317c ethHw_protect_set
00003228 ethHw_protect_get
00003288 ethHw_port_rate_ingress_control_set
00003398 ethHw_port_rate_ingress_control_get
000034a4 ethHw_cosq_enable_set
00003550 ethHw_cosq_enable_get
000035c0 ethHw_cosq_ip_mac_layer_set
00003708 ethHw_cosq_ip_mac_layer_get
000037b8 ethHw_port_tc_map_set
000038b8 ethHw_port_tc_map_get
00003948 ethHw_port_dscp_map_mode_set
00003a00 ethHw_port_dscp_map_mode_get
00003a6c ethHw_phy_powerdown_set
00003af8 ethHw_phy_powerdown_get
00003b50 ethHw_phy_irq_status_get
00003b68 ethHw_phy_irq_status_set
00003b80 ethHw_phy_irq_mask_get
00003b98 ethHw_phy_irq_mask_set
00003bb0 ethHw_generate_refresh_count_list
00003c1c _ethHw_mii_access_timeout
00003c6c ethHw_port_phy_get
00003d30 ethHw_port_phy_set
00003dd0 _ethHw_arl_access_timeout
00003e18 _ethHw_arl_aging_timeout
00003e68 ethHw_l2_addr_delete_by_vlan_port
00003f30 ethHw_l2_addr_delete_by_vlan
00003fd0 ethHw_l2_addr_delete_by_port
00004078 ethHw_l2_clear
000040e4 _ethHw_vlan_access_timeout
00004134 ethHw_vlan_port_remove
00004214 ethHw_vlan_port_add
000042f8 ethHw_vlan_port_get
000043c4 ethHw_vlan_destroy_all
00004424 ethHw_vlan_destroy
000044ec _ethHw_vlan_evt_timeout
00004540 ethHw_vlan_evt_clear
00004634 ethHw_vlan_init
000048d0 ethHw_vlan_evt_get
00004990 ethHw_vlan_evt_add
00004a30 ethHw_port_dscp_map_get
00004ae0 ethHw_l2_bpdu_get
00004b84 ethHw_mirror_mac_get
00004c64 ethHw_l2_cache_get
00004d64 ethHw_prio_remap_get
00004e08 ethHw_stat_get
00006b84 ethHw_stat_get32
00006bb0 ethHw_l2_search_next
00006dc8 ethHw_port_dscp_map_set
00006f8c ethHw_l2_bpdu_set
00007088 ethHw_mirror_mac_set
00007268 ethHw_l2_cache_delete
0000734c ethHw_l2_cache_delete_all
00007380 ethHw_l2_cache_init
00007394 ethHw_l2_cache_set
0000757c ethHw_prio_remap_set
000076a0 ethHw_l2_addr_add
00007a6c ethHw_l2_addr_delete
00007aa0 ethHw_init
00007bd0 ethHw_cfp_rule_t_init
00007c0c ethHw_cfp_udf_t_init
00007c74 ethHw_cfp_udf_set
00007d9c ethHw_cfp_udf_clear
00007e68 ethHw_cfp_udf_init
0000805c ethHw_cfp_udf_get
00008178 ethHw_cfp_util_generate_cfp_rate_ref_cap_list
000081a4 ethHw_cfp_util_generate_refresh_count_list
00008210 ethHw_cfp_util_rule_t_rate_set
00008360 _ethHw_cfp_access_timeout
000083a8 ethHw_cfp_rule_get
0000858c ethHw_cfp_rule_set
000087f4 ethHw_cfp_rule_clear
0000887c ethHw_cfp_init
000088a8 ethHw_cfp_enable_get
00008910 ethHw_cfp_enable_set
000089bc ethHw_cmd
```

## `halaudio.ko`

43 functions, 23 data objects.

```
00000000 cleanup_module
00000000 halAudioSetSuperUser
00000000 halaudio_exit
00000000 halaudio_init
00000000 init_module
00000054 halAudioSetCsxFrameSync
00000074 halaudio_find_backup_interface_unsafe
000000d4 halaudio_unlock_codec_unsafe
000000f0 halAudioSetSyncFlag
0000015c halAudioSetCsxIoPoints
00000230 halAudioGetCodecInfo
000002d0 halAudioRead
000003e4 halAudioWrite
000004f8 halAudioGetEquParms
000005c4 halAudioSetEquParms
000006c4 halAudioGetFreq
00000788 halaudio_io_cb
000007a4 halAudioGetPower
000007ec halAudioSetGain
00000938 halAudioGetGainInfo
00000a50 halAudioUnlockCodec
00000af0 halAudioLockCodec
00000ba0 halaudio_free_gmutexes
00000c24 halaudio_del_codec_unsafe
00000ca4 halaudio_del_interface_unsafe
00000e14 halaudio_cleanup_clientp
00000e60 halAudioGetHardwareInfo
00000ea4 halaudio_set_power_unsafe
00001104 halaudio_pm_resume
0000120c halaudio_pm_suspend
000012fc halAudioSetPower
000013b8 halAudioFreeClient
000014a0 halaudio_enable_interface_unsafe
00001730 halaudio_enable_interface
000017c4 halAudioDelInterface
00001820 halAudioEnableInterface
00001898 halAudioSetFreq
00001a88 halAudioGetInterfaceInfo
00001b34 halAudioAddInterface
00001eec halAudioAllocateClient
00001fec halaudio_frame_elapsed
00002130 halAudioQueryCodecByName
000021b0 halAudioQueryInterfaceByName
```

## `amxr.ko`

43 functions, 36 data objects.

```
00000000 amxr_dec_dst_cnxcount_unsafe
00000000 amxr_exit
00000000 amxr_init
00000000 cleanup_module
00000000 init_module
00000038 amxr_info_from_cnxl
00000118 amxr_set_cnxloss
000001c0 amxr_get_cnxloss
00000250 amxr_free_resources
000002b8 amxr_free_cnxl_lnode
000002ec amxr_init_cnxdstl_element
00000344 amxrGetInfo
00000380 amxr_resample
00000418 amxr_straight_through_mix
0000056c amxr_extract_and_deposit_mix
0000081c amxr_convert_to_mono_mix
000009f0 amxr_duplicate_mono_mix
00000c24 amxrServiceUnsyncPort
00000dd4 amxrElapsedTime
00000f60 amxr_del_cnxl_unsafe
0000102c amxrSetPortSrcChannels
000011b0 amxrGetCnxListByDst
00001318 amxrGetCnxListBySrc
00001470 amxrGetCnxLoss
000015c0 amxrSetCnxLoss
00001710 amxrGetPortInfo
00001834 amxr_del_dstport_unsafe
000018d0 amxr_del_dst_from_cnxl_unsafe
0000198c amxrRemovePort
00001c2c amxrDisconnect
00001dd8 amxr_alloc_resampler
00001e50 amxr_add_cnx_unsafe
00002150 amxrSetPortDstChannels
000023c4 amxrSetPortSrcFreq
000026b4 amxrSetPortDstFreq
00002b0c amxrConnect
00002db4 amxrCreatePort
00002ef4 amxrCResample
00002ff4 amxr_check_resample_rates
00003180 amxr_get_resampler
000031d4 amxrCVectorAdd
00003238 amxrCVectorMpyQ16
0000327c amxrCVectorMacQ16
```

## `amxr_user_hook.ko`

9 functions, 24 data objects.

```
00000000 amxr_user_hook_exit
00000000 amxr_user_hook_init
00000000 amxr_user_hook_reset
00000000 cleanup_module
00000000 init_module
00000074 amxrUserHookCbkGetDst
00000100 amxrUserHookCbkGetSrc
00000190 amxr_user_hook_ioctl
000003fc amxrUserHookCbkDstDone
```

## `halaudio_apm.ko`

50 functions, 49 data objects.

```
00000000 apmGetFreq
00000000 cleanup_module
00000000 halaudio_exit
00000000 halaudio_init
00000000 init_module
00000024 apmHeadsetExit
00000030 apmDigGainGet
000000a0 apmHeadsetInit
000000a4 apmSidetoneGainGet
000000e8 apmMixerCb_IngressGetPtr
00000110 apmMixerCb_EgressGetPtr
00000138 apmCsxSet
000001dc apmEquParmGet
00000240 apmMixerCb_EgressFlush
00000288 apmSetMicDetectOps
000002f8 apmCodecInfo
000003d8 apmWrite
00000424 apmEquParmSet
0000050c apmSidetoneGainSet
000005a0 apmDigGainSet
00000650 apmAnaGainGet
000007dc apmAnaGainSet
00000928 apmSetFreq
00000ab0 apmPmResume
00000b3c apmPmShutdown
00000b98 apmDacRampDown
00000c54 apmAnaPowerDown
00000de0 apmEnableMicDetect
00000e48 apmDisable
00001080 apmEnable
000010fc apmPrepare
000013f0 apmDmaEgressDoTransfer
00001528 apmDmaEgressHandler
000015e0 apmMixerCb_EgressDone
00001634 apmDmaIngressHandler
000017c4 apmDmaTerm
000018bc apmExit
00001a94 proc_doSineGen
00001ae8 proc_doApmLoop
00001b54 apmReadProc
00001f50 apmInit
00002770 apm_isr
00002898 headset_poll
000028f8 headset_release
00002960 headset_wake
00002b30 headset_open
00002c78 apm_mic_in_detect
00002cbc micdet_timedout
00002dac headset_ioctl
00002ed0 headset_readproc
```

## `halaudio_i2s.ko`

34 functions, 32 data objects.

```
00000000 cleanup_module
00000000 i2sGetFreq
00000000 i2s_exit
00000000 i2s_init
00000000 init_module
00000024 i2sAnaPowerDown
00000038 i2sAnaGainSet
0000004c i2sAnaGainGet
00000060 i2sDigGainSet
00000074 i2sDigGainGet
00000088 i2sSidetoneGainSet
0000009c i2sSidetoneGainGet
000000b0 i2sMixerCb_IngressGetPtr
000000e0 i2sMixerCb_EgressGetPtr
00000110 i2sCsxSet
00000194 i2sCodecInfo
00000234 i2sMixerCb_EgressFlush
00000280 i2sWrite
000002ac i2sSetFreq
00000400 i2sPmResume
00000438 i2sPmShutdown
00000490 i2sEnable
00000500 i2sDisable
00000634 i2sPrepare
00000a18 i2sDmaIngressHandler
00000b18 i2sDmaEgressDoTransfer
00000c64 i2sDmaEgressHandler
00000ce4 i2sMixerCb_EgressDone
00000d30 i2sDmaTerm
00000e14 i2sExit
00000ff4 proc_doSineGen
00001058 proc_doEg2IgLoopback
000010b4 i2sInit
00001734 i2sReadProc
```

## `halaudio_pcm.ko`

33 functions, 36 data objects.

```
00000000 cleanup_module
00000000 init_module
00000000 pcmGetFreq
00000000 pcm_exit
00000000 pcm_init
00000000 pcm_probe
0000001c pcm_remove
00000030 pcmMixerCb_IngressGetPtr
00000044 pcmMixerCb_EgressGetPtr
00000064 reset_bt
00000280 pcm_platform_exit
00000394 pcmCsxSet
00000404 pcmEquParmGet
00000444 pcmEquParmSet
00000484 pcmMixerCb_EgressFlush
000004a0 pcmCodecInfo
0000054c pcmWrite
0000058c pcmSetFreq
000006c4 pcmPmResume
000006e4 pcmPmShutdown
00000720 pcmEnable
00000828 pcmDisableNoCheck
000009ec pcmDisable
00000a14 pcmPrepare
00000d40 pcmDmaIngressHandler
00000ed8 pcmDmaEgressHandler
00001060 pcmDmaTerm
00001194 pcmExit
000013a8 proc_doBtReset
00001498 proc_doSineGen
000014f4 proc_doEg2IgLoopback
00001548 pcmInit
00001c44 pcmReadProc
```

## `halCodecRdxServer.ko`

16 functions, 101 data objects.

```
00000000 cleanup_module
00000000 hal_rdx_exit
00000000 hal_rdx_init
00000000 init_module
00000000 run_proc_handler
000000d4 hal_rdx_thread
000001e4 halCodecAmxrCbkGetDst
0000024c halCodecRdxAmxrCbkGetSrc
000002d4 halCodecStopRdxTask
00000300 halCodecAmxrCbkDstDone
00000520 rdxRecvEventHandler
00000578 rdxSendEventHandler
000005d0 halCodecRdxTask
00001260 rdxMemFreeEventHandler
000012cc rdxMemAllocEventHandler
000013a8 rdxCtrlEventHandler
```

## Kernel image (built-in drivers)

The stock kernel is a 2.6.27 `zImage`. After decompression, kallsyms yields
24,037 symbols. The addresses below are link addresses with the standard
`0xc0008000` base (recover them with `tools/re/fw-symbolize.sh`).

| Symbol | Address | Role |
|---|---|---|
| `esw_probe` | `0xc01918e0` | ESW char device, major 230 |
| `esw_cmd_register` | `0xc0191888` | installs the switch HAL callback |
| `esw_ioctl` | `0xc0191928` | userspace switch commands |
| `ethHw_Init` | `0xc0040f14` | switch core bring-up |
| `ethHw_chipConfig` | `0xc0040dd0` | per-PHY setup |
| `ethHw_miiGet` / `ethHw_miiSet` | `0xc00405b0` / `0xc0040664` | MDIO |
| `ethHw_macEnableSet` | `0xc003f678` | port MAC enable |
| `ethHw_arlEntrySet` | `0xc0040a18` | L2 table |
| `bcmring_net_probe` | `0xc01a770c` | netdev probe |
| `bcmring_net_open` | `0xc01a90e0` | DMA/MAC setup |
| `bcmring_net_hard_start_xmit` | `0xc01a8ccc` | TX queue |
| `halaudio_probe` | `0xc0014124` | `/dev/halaudio` char device |
| `halaudio_ioctl` | `0xc0197124` | ioctl dispatcher |
| `halaudio_read` / `halaudio_write` | `0xc0197798` / `0xc0197624` | PCM path |
| `amxr_ioctl` | `0xc0199764` | `/dev/amxr` ioctl dispatcher |
| `ApmHw_init` | `0xc003c388` | APM codec init |
| `ApmHw_ChEnable` / `ApmHw_ChDisable` | `0xc003bf58` / `0xc0039588` | APM channels |
| `ApmHw_SampleFreqSet` | `0xc00397a8` | APM rate |
| `I2sHw_Init` | `0xc0038608` | I2S controller init |
| `I2sHw_SetConfig` | `0xc0037780` | I2S format |
| `dmacHw_initDma` | `0xc002ee40` | DMA controller init |
| `dmacHw_initiateTransfer` | `0xc002ea98` | DMA transfer |
