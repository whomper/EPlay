| SPDX-License-Identifier: GPL-2.0-or-later
| Copyright (C) 2026 AERA | Erez Yaary
| pad.S - written by tools/mkpad.py against this commit's build/atari/eplay.map (the profiling build at the shipped layout): do not edit.
| 734 pads, 126712 bytes, each section at its place there, mod the 68030's
| 256-byte caches (the 68030's build alone; the Makefile keeps each one)
	.section ".text.!","ax"
	.globl ep_pad_0
ep_pad_0:
	.space 184
	.section ".text.0hot.10tick!","ax"
	.globl ep_pad_1
ep_pad_1:
	.space 16
	.section ".text.0hot.12tick_quiet!","ax"
	.globl ep_pad_2
ep_pad_2:
	.space 158
	.section ".text.0hot.21snd_room!","ax"
	.globl ep_pad_3
ep_pad_3:
	.space 250
	.section ".text.0hot.40dspmp3_tick_status!","ax"
	.globl ep_pad_4
ep_pad_4:
	.space 206
	.section ".text.0hot.5Gdrums!","ax"
	.globl ep_pad_5
ep_pad_5:
	.space 246
	.section ".text.0hot.63dspsn_poll!","ax"
	.globl ep_pad_6
ep_pad_6:
	.space 92
	.section ".text.0hot.68dspopn_tick!","ax"
	.globl ep_pad_7
ep_pad_7:
	.space 196
	.section ".text.0hot.69opnd_write!","ax"
	.globl ep_pad_8
ep_pad_8:
	.space 2
	.section ".text.0hot.6Bopnd_ch_steps!","ax"
	.globl ep_pad_9
ep_pad_9:
	.space 22
	.section ".text.0hot.6Fsncmd_write!","ax"
	.globl ep_pad_10
ep_pad_10:
	.space 170
	.section ".text.0hot.6Jsncmd_amp!","ax"
	.globl ep_pad_11
ep_pad_11:
	.space 120
	.section ".text.0hot.70mp_tick!","ax"
	.globl ep_pad_12
ep_pad_12:
	.space 106
	.section ".text.0hot.72dspopl_tick!","ax"
	.globl ep_pad_13
ep_pad_13:
	.space 194
	.section ".text.1st.dspopl.dspopl_open!","ax"
	.globl ep_pad_14
ep_pad_14:
	.space 236
	.section ".text.1st.dspopl.dspopl_spare!","ax"
	.globl ep_pad_15
ep_pad_15:
	.space 226
	.section ".text.1st.dspopl.dspopl_volume!","ax"
	.globl ep_pad_16
ep_pad_16:
	.space 168
	.section ".text.1st.dspopn.dspopn_open!","ax"
	.globl ep_pad_17
ep_pad_17:
	.space 236
	.section ".text.1st.dspopn.dspopn_spare!","ax"
	.globl ep_pad_18
ep_pad_18:
	.space 226
	.section ".text.1st.dspopn.dspopn_volume!","ax"
	.globl ep_pad_19
ep_pad_19:
	.space 182
	.section ".text.1st.dspsn.dspsn_open!","ax"
	.globl ep_pad_20
ep_pad_20:
	.space 224
	.section ".text.1st.dspsn.dspsn_spare!","ax"
	.globl ep_pad_21
ep_pad_21:
	.space 226
	.section ".text.1st.inflate.codes!","ax"
	.globl ep_pad_22
ep_pad_22:
	.space 114
	.section ".text.1st.inflate.inflate_gzip!","ax"
	.globl ep_pad_23
ep_pad_23:
	.space 230
	.section ".text.1st.inflate.inflate_raw!","ax"
	.globl ep_pad_24
ep_pad_24:
	.space 10
	.section ".text.1st.inflate.inflate_read!","ax"
	.globl ep_pad_25
ep_pad_25:
	.space 154
	.section ".text.1st.inflate.take!","ax"
	.globl ep_pad_26
ep_pad_26:
	.space 130
	.section ".text.1st.inflate.z_byte!","ax"
	.globl ep_pad_27
ep_pad_27:
	.space 164
	.section ".text.1st.inflate.z_decode!","ax"
	.globl ep_pad_28
ep_pad_28:
	.space 252
	.section ".text.1st.inflate.z_dynamic!","ax"
	.globl ep_pad_29
ep_pad_29:
	.space 194
	.section ".text.1st.inflate.z_take_slow!","ax"
	.globl ep_pad_30
ep_pad_30:
	.space 166
	.section ".text.1st.list.list_add.part.0!","ax"
	.globl ep_pad_31
ep_pad_31:
	.space 72
	.section ".text.1st.list.list_set_tags!","ax"
	.globl ep_pad_32
ep_pad_32:
	.space 152
	.section ".text.1st.list.list_step!","ax"
	.globl ep_pad_33
ep_pad_33:
	.space 72
	.section ".text.about_draw!","ax"
	.globl ep_pad_34
ep_pad_34:
	.space 174
	.section ".text.acc_own_call!","ax"
	.globl ep_pad_35
ep_pad_35:
	.space 20
	.section ".text.add!","ax"
	.globl ep_pad_36
ep_pad_36:
	.space 242
	.section ".text.add_host!","ax"
	.globl ep_pad_37
ep_pad_37:
	.space 112
	.section ".text.add_names!","ax"
	.globl ep_pad_38
ep_pad_38:
	.space 138
	.section ".text.add_one!","ax"
	.globl ep_pad_39
ep_pad_39:
	.space 50
	.section ".text.add_playlist!","ax"
	.globl ep_pad_40
ep_pad_40:
	.space 188
	.section ".text.adder_set!","ax"
	.globl ep_pad_41
ep_pad_41:
	.space 84
	.section ".text.aes!","ax"
	.globl ep_pad_42
ep_pad_42:
	.space 118
	.section ".text.alert!","ax"
	.globl ep_pad_43
ep_pad_43:
	.space 28
	.section ".text.alloc.part.0!","ax"
	.globl ep_pad_44
ep_pad_44:
	.space 96
	.section ".text.app_main!","ax"
	.globl ep_pad_45
ep_pad_45:
	.space 94
	.section ".text.appl_exit!","ax"
	.globl ep_pad_46
ep_pad_46:
	.space 12
	.section ".text.appl_search!","ax"
	.globl ep_pad_47
ep_pad_47:
	.space 190
	.section ".text.apply_volume!","ax"
	.globl ep_pad_48
ep_pad_48:
	.space 22
	.section ".text.art_draw!","ax"
	.globl ep_pad_49
ep_pad_49:
	.space 40
	.section ".text.art_soft!","ax"
	.globl ep_pad_50
ep_pad_50:
	.space 224
	.section ".text.art_step!","ax"
	.globl ep_pad_51
ep_pad_51:
	.space 146
	.section ".text.ask.constprop.0!","ax"
	.globl ep_pad_52
ep_pad_52:
	.space 84
	.section ".text.atoi!","ax"
	.globl ep_pad_53
ep_pad_53:
	.space 198
	.section ".text.atol!","ax"
	.globl ep_pad_54
ep_pad_54:
	.space 198
	.section ".text.av_init!","ax"
	.globl ep_pad_55
ep_pad_55:
	.space 128
	.section ".text.av_message!","ax"
	.globl ep_pad_56
ep_pad_56:
	.space 194
	.section ".text.av_shared!","ax"
	.globl ep_pad_57
ep_pad_57:
	.space 10
	.section ".text.av_window!","ax"
	.globl ep_pad_58
ep_pad_58:
	.space 248
	.section ".text.badge!","ax"
	.globl ep_pad_59
ep_pad_59:
	.space 178
	.section ".text.badge.part.0!","ax"
	.globl ep_pad_60
ep_pad_60:
	.space 26
	.section ".text.badge_draw!","ax"
	.globl ep_pad_61
ep_pad_61:
	.space 202
	.section ".text.bar_area!","ax"
	.globl ep_pad_62
ep_pad_62:
	.space 44
	.section ".text.bar_btn_area!","ax"
	.globl ep_pad_63
ep_pad_63:
	.space 228
	.section ".text.bar_colours!","ax"
	.globl ep_pad_64
ep_pad_64:
	.space 198
	.section ".text.bar_colours_back!","ax"
	.globl ep_pad_65
ep_pad_65:
	.space 54
	.section ".text.bar_draw!","ax"
	.globl ep_pad_66
ep_pad_66:
	.space 100
	.section ".text.bar_fn!","ax"
	.globl ep_pad_67
ep_pad_67:
	.space 106
	.section ".text.bar_hit!","ax"
	.globl ep_pad_68
ep_pad_68:
	.space 188
	.section ".text.bar_layout!","ax"
	.globl ep_pad_69
ep_pad_69:
	.space 10
	.section ".text.bar_pos_at!","ax"
	.globl ep_pad_70
ep_pad_70:
	.space 48
	.section ".text.bar_text!","ax"
	.globl ep_pad_71
ep_pad_71:
	.space 46
	.section ".text.bar_tip!","ax"
	.globl ep_pad_72
ep_pad_72:
	.space 176
	.section ".text.bar_vol_at!","ax"
	.globl ep_pad_73
ep_pad_73:
	.space 60
	.section ".text.begin!","ax"
	.globl ep_pad_74
ep_pad_74:
	.space 182
	.section ".text.begin_prog!","ax"
	.globl ep_pad_75
ep_pad_75:
	.space 254
	.section ".text.body_bytes.constprop.0!","ax"
	.globl ep_pad_76
ep_pad_76:
	.space 50
	.section ".text.boot!","ax"
	.globl ep_pad_77
ep_pad_77:
	.space 126
	.section ".text.box!","ax"
	.globl ep_pad_78
ep_pad_78:
	.space 154
	.section ".text.box_run!","ax"
	.globl ep_pad_79
ep_pad_79:
	.space 234
	.section ".text.busy_idle!","ax"
	.globl ep_pad_80
ep_pad_80:
	.space 244
	.section ".text.button!","ax"
	.globl ep_pad_81
ep_pad_81:
	.space 172
	.section ".text.button.constprop.0!","ax"
	.globl ep_pad_82
ep_pad_82:
	.space 152
	.section ".text.cf_cookie!","ax"
	.globl ep_pad_83
ep_pad_83:
	.space 42
	.section ".text.close_gaps!","ax"
	.globl ep_pad_84
ep_pad_84:
	.space 146
	.section ".text.cmp3_can!","ax"
	.globl ep_pad_85
ep_pad_85:
	.space 98
	.section ".text.cmp3_cpu!","ax"
	.globl ep_pad_86
ep_pad_86:
	.space 18
	.section ".text.cmp3_kind!","ax"
	.globl ep_pad_87
ep_pad_87:
	.space 90
	.section ".text.cmp3_load!","ax"
	.globl ep_pad_88
ep_pad_88:
	.space 132
	.section ".text.cmp_put!","ax"
	.globl ep_pad_89
ep_pad_89:
	.space 230
	.section ".text.command.part.0!","ax"
	.globl ep_pad_90
ep_pad_90:
	.space 204
	.section ".text.conn_log!","ax"
	.globl ep_pad_91
ep_pad_91:
	.space 186
	.section ".text.conn_log_append!","ax"
	.globl ep_pad_92
ep_pad_92:
	.space 230
	.section ".text.conn_log_flush!","ax"
	.globl ep_pad_93
ep_pad_93:
	.space 198
	.section ".text.conn_log_idle!","ax"
	.globl ep_pad_94
ep_pad_94:
	.space 84
	.section ".text.conn_open!","ax"
	.globl ep_pad_95
ep_pad_95:
	.space 142
	.section ".text.conn_rest!","ax"
	.globl ep_pad_96
ep_pad_96:
	.space 8
	.section ".text.conn_turn!","ax"
	.globl ep_pad_97
ep_pad_97:
	.space 184
	.section ".text.cpu080_probe!","ax"
	.globl ep_pad_98
ep_pad_98:
	.space 148
	.section ".text.cpu_is_080!","ax"
	.globl ep_pad_99
ep_pad_99:
	.space 128
	.section ".text.cpu_share_on!","ax"
	.globl ep_pad_100
ep_pad_100:
	.space 120
	.section ".text.crash_install!","ax"
	.globl ep_pad_101
ep_pad_101:
	.space 84
	.section ".text.crash_landing!","ax"
	.globl ep_pad_102
ep_pad_102:
	.space 254
	.section ".text.crash_vbl_on!","ax"
	.globl ep_pad_103
ep_pad_103:
	.space 150
	.section ".text.cut.isra.0!","ax"
	.globl ep_pad_104
ep_pad_104:
	.space 206
	.section ".text.db_spare!","ax"
	.globl ep_pad_105
ep_pad_105:
	.space 230
	.section ".text.dither_whole!","ax"
	.globl ep_pad_106
ep_pad_106:
	.space 64
	.section ".text.dlg_area!","ax"
	.globl ep_pad_107
ep_pad_107:
	.space 4
	.section ".text.dlg_close!","ax"
	.globl ep_pad_108
ep_pad_108:
	.space 214
	.section ".text.dlg_cut!","ax"
	.globl ep_pad_109
ep_pad_109:
	.space 4
	.section ".text.dlg_do!","ax"
	.globl ep_pad_110
ep_pad_110:
	.space 102
	.section ".text.dlg_draw!","ax"
	.globl ep_pad_111
ep_pad_111:
	.space 2
	.section ".text.dlg_draw_range!","ax"
	.globl ep_pad_112
ep_pad_112:
	.space 248
	.section ".text.dlg_evnt_!","ax"
	.globl ep_pad_113
ep_pad_113:
	.space 128
	.section ".text.dlg_find!","ax"
	.globl ep_pad_114
ep_pad_114:
	.space 236
	.section ".text.dlg_in_window!","ax"
	.globl ep_pad_115
ep_pad_115:
	.space 248
	.section ".text.dlg_more!","ax"
	.globl ep_pad_116
ep_pad_116:
	.space 248
	.section ".text.dlg_press_waiting!","ax"
	.globl ep_pad_117
ep_pad_117:
	.space 210
	.section ".text.dns_query!","ax"
	.globl ep_pad_118
ep_pad_118:
	.space 226
	.section ".text.dp_reply!","ax"
	.globl ep_pad_119
ep_pad_119:
	.space 248
	.section ".text.drain.constprop.0!","ax"
	.globl ep_pad_120
ep_pad_120:
	.space 114
	.section ".text.draw_all_fn!","ax"
	.globl ep_pad_121
ep_pad_121:
	.space 160
	.section ".text.draw_art!","ax"
	.globl ep_pad_122
ep_pad_122:
	.space 12
	.section ".text.draw_changed!","ax"
	.globl ep_pad_123
ep_pad_123:
	.space 20
	.section ".text.draw_list!","ax"
	.globl ep_pad_124
ep_pad_124:
	.space 190
	.section ".text.draw_obj!","ax"
	.globl ep_pad_125
ep_pad_125:
	.space 30
	.section ".text.draw_out!","ax"
	.globl ep_pad_126
ep_pad_126:
	.space 170
	.section ".text.draw_row!","ax"
	.globl ep_pad_127
ep_pad_127:
	.space 78
	.section ".text.draw_seg!","ax"
	.globl ep_pad_128
ep_pad_128:
	.space 80
	.section ".text.draw_some!","ax"
	.globl ep_pad_129
ep_pad_129:
	.space 2
	.section ".text.draw_type!","ax"
	.globl ep_pad_130
ep_pad_130:
	.space 176
	.section ".text.drawn!","ax"
	.globl ep_pad_131
ep_pad_131:
	.space 248
	.section ".text.dsp_check_poll!","ax"
	.globl ep_pad_132
ep_pad_132:
	.space 228
	.section ".text.dspgms_busy!","ax"
	.globl ep_pad_133
ep_pad_133:
	.space 248
	.section ".text.dspgms_late!","ax"
	.globl ep_pad_134
ep_pad_134:
	.space 248
	.section ".text.dspgms_open!","ax"
	.globl ep_pad_135
ep_pad_135:
	.space 230
	.section ".text.dspgms_play!","ax"
	.globl ep_pad_136
ep_pad_136:
	.space 204
	.section ".text.dspgms_poll!","ax"
	.globl ep_pad_137
ep_pad_137:
	.space 234
	.section ".text.dspgms_step!","ax"
	.globl ep_pad_138
ep_pad_138:
	.space 182
	.section ".text.dspmp3_again!","ax"
	.globl ep_pad_139
ep_pad_139:
	.space 206
	.section ".text.dspmp3_load_counts!","ax"
	.globl ep_pad_140
ep_pad_140:
	.space 198
	.section ".text.dspmp3_open!","ax"
	.globl ep_pad_141
ep_pad_141:
	.space 254
	.section ".text.dspmp3_stall_test!","ax"
	.globl ep_pad_142
ep_pad_142:
	.space 2
	.section ".text.dspmp3_stream_aligns!","ax"
	.globl ep_pad_143
ep_pad_143:
	.space 212
	.section ".text.dspmp3_stream_misses!","ax"
	.globl ep_pad_144
ep_pad_144:
	.space 248
	.section ".text.dspmp3_stream_stalled!","ax"
	.globl ep_pad_145
ep_pad_145:
	.space 226
	.section ".text.each.part.0!","ax"
	.globl ep_pad_146
ep_pad_146:
	.space 196
	.section ".text.edge_rows!","ax"
	.globl ep_pad_147
ep_pad_147:
	.space 64
	.section ".text.emu_sup_magic!","ax"
	.globl ep_pad_148
ep_pad_148:
	.space 242
	.section ".text.evnt_multi_emu!","ax"
	.globl ep_pad_149
ep_pad_149:
	.space 24
	.section ".text.fb_run!","ax"
	.globl ep_pad_150
ep_pad_150:
	.space 164
	.section ".text.feed!","ax"
	.globl ep_pad_151
ep_pad_151:
	.space 172
	.section ".text.feed_poll!","ax"
	.globl ep_pad_152
ep_pad_152:
	.space 240
	.section ".text.feed_xb_us!","ax"
	.globl ep_pad_153
ep_pad_153:
	.space 108
	.section ".text.fetch_piece!","ax"
	.globl ep_pad_154
ep_pad_154:
	.space 178
	.section ".text.figure!","ax"
	.globl ep_pad_155
ep_pad_155:
	.space 118
	.section ".text.filepick_save!","ax"
	.globl ep_pad_156
ep_pad_156:
	.space 48
	.section ".text.fill_one!","ax"
	.globl ep_pad_157
ep_pad_157:
	.space 134
	.section ".text.find_dialog!","ax"
	.globl ep_pad_158
ep_pad_158:
	.space 248
	.section ".text.find_in!","ax"
	.globl ep_pad_159
ep_pad_159:
	.space 178
	.section ".text.find_server!","ax"
	.globl ep_pad_160
ep_pad_160:
	.space 174
	.section ".text.flush_in!","ax"
	.globl ep_pad_161
ep_pad_161:
	.space 32
	.section ".text.flush_super!","ax"
	.globl ep_pad_162
ep_pad_162:
	.space 250
	.section ".text.font_back!","ax"
	.globl ep_pad_163
ep_pad_163:
	.space 112
	.section ".text.foot_fn!","ax"
	.globl ep_pad_164
ep_pad_164:
	.space 250
	.section ".text.footer!","ax"
	.globl ep_pad_165
ep_pad_165:
	.space 110
	.section ".text.fp_go!","ax"
	.globl ep_pad_166
ep_pad_166:
	.space 214
	.section ".text.fsel_exinput!","ax"
	.globl ep_pad_167
ep_pad_167:
	.space 140
	.section ".text.full_note!","ax"
	.globl ep_pad_168
ep_pad_168:
	.space 86
	.section ".text.get!","ax"
	.globl ep_pad_169
ep_pad_169:
	.space 172
	.section ".text.get_as!","ax"
	.globl ep_pad_170
ep_pad_170:
	.space 150
	.section ".text.get_line!","ax"
	.globl ep_pad_171
ep_pad_171:
	.space 252
	.section ".text.give!","ax"
	.globl ep_pad_172
ep_pad_172:
	.space 160
	.section ".text.grow!","ax"
	.globl ep_pad_173
ep_pad_173:
	.space 134
	.section ".text.h_slider!","ax"
	.globl ep_pad_174
ep_pad_174:
	.space 104
	.section ".text.h_title!","ax"
	.globl ep_pad_175
ep_pad_175:
	.space 220
	.section ".text.handshake!","ax"
	.globl ep_pad_176
ep_pad_176:
	.space 72
	.section ".text.header!","ax"
	.globl ep_pad_177
ep_pad_177:
	.space 98
	.section ".text.held_msg!","ax"
	.globl ep_pad_178
ep_pad_178:
	.space 218
	.section ".text.http_close_all!","ax"
	.globl ep_pad_179
ep_pad_179:
	.space 232
	.section ".text.http_request!","ax"
	.globl ep_pad_180
ep_pad_180:
	.space 66
	.section ".text.http_sink!","ax"
	.globl ep_pad_181
ep_pad_181:
	.space 52
	.section ".text.hw_once!","ax"
	.globl ep_pad_182
ep_pad_182:
	.space 40
	.section ".text.icon256_pens.constprop.0!","ax"
	.globl ep_pad_183
ep_pad_183:
	.space 74
	.section ".text.icon_pens!","ax"
	.globl ep_pad_184
ep_pad_184:
	.space 226
	.section ".text.info!","ax"
	.globl ep_pad_185
ep_pad_185:
	.space 228
	.section ".text.item!","ax"
	.globl ep_pad_186
ep_pad_186:
	.space 234
	.section ".text.join.isra.0!","ax"
	.globl ep_pad_187
ep_pad_187:
	.space 142
	.section ".text.jpeg_on_dsp!","ax"
	.globl ep_pad_188
ep_pad_188:
	.space 234
	.section ".text.keep_place!","ax"
	.globl ep_pad_189
ep_pad_189:
	.space 154
	.section ".text.label!","ax"
	.globl ep_pad_190
ep_pad_190:
	.space 146
	.section ".text.layout!","ax"
	.globl ep_pad_191
ep_pad_191:
	.space 216
	.section ".text.lf_forget!","ax"
	.globl ep_pad_192
ep_pad_192:
	.space 236
	.section ".text.lf_init!","ax"
	.globl ep_pad_193
ep_pad_193:
	.space 234
	.section ".text.libh_button!","ax"
	.globl ep_pad_194
ep_pad_194:
	.space 148
	.section ".text.libh_font_changed!","ax"
	.globl ep_pad_195
ep_pad_195:
	.space 34
	.section ".text.libh_heard!","ax"
	.globl ep_pad_196
ep_pad_196:
	.space 160
	.section ".text.libh_heard_at!","ax"
	.globl ep_pad_197
ep_pad_197:
	.space 184
	.section ".text.libh_key!","ax"
	.globl ep_pad_198
ep_pad_198:
	.space 94
	.section ".text.libh_message!","ax"
	.globl ep_pad_199
ep_pad_199:
	.space 96
	.section ".text.libh_open!","ax"
	.globl ep_pad_200
ep_pad_200:
	.space 142
	.section ".text.libh_picture!","ax"
	.globl ep_pad_201
ep_pad_201:
	.space 56
	.section ".text.libh_quitting!","ax"
	.globl ep_pad_202
ep_pad_202:
	.space 66
	.section ".text.libh_signin!","ax"
	.globl ep_pad_203
ep_pad_203:
	.space 248
	.section ".text.libh_step!","ax"
	.globl ep_pad_204
ep_pad_204:
	.space 238
	.section ".text.libh_url!","ax"
	.globl ep_pad_205
ep_pad_205:
	.space 192
	.section ".text.list_press!","ax"
	.globl ep_pad_206
ep_pad_206:
	.space 14
	.section ".text.list_write!","ax"
	.globl ep_pad_207
ep_pad_207:
	.space 230
	.section ".text.loadw_step!","ax"
	.globl ep_pad_208
ep_pad_208:
	.space 186
	.section ".text.log_add!","ax"
	.globl ep_pad_209
ep_pad_209:
	.space 24
	.section ".text.lw_sub!","ax"
	.globl ep_pad_210
ep_pad_210:
	.space 34
	.section ".text.m3u_add!","ax"
	.globl ep_pad_211
ep_pad_211:
	.space 150
	.section ".text.m3u_read!","ax"
	.globl ep_pad_212
ep_pad_212:
	.space 174
	.section ".text.main_list_changed!","ax"
	.globl ep_pad_213
ep_pad_213:
	.space 184
	.section ".text.make!","ax"
	.globl ep_pad_214
ep_pad_214:
	.space 82
	.section ".text.make_pal!","ax"
	.globl ep_pad_215
ep_pad_215:
	.space 234
	.section ".text.map_see!","ax"
	.globl ep_pad_216
ep_pad_216:
	.space 94
	.section ".text.mask_tri!","ax"
	.globl ep_pad_217
ep_pad_217:
	.space 250
	.section ".text.measure!","ax"
	.globl ep_pad_218
ep_pad_218:
	.space 16
	.section ".text.memchr!","ax"
	.globl ep_pad_219
ep_pad_219:
	.space 178
	.section ".text.message!","ax"
	.globl ep_pad_220
ep_pad_220:
	.space 144
	.section ".text.meter_segs!","ax"
	.globl ep_pad_221
ep_pad_221:
	.space 28
	.section ".text.mfp_read!","ax"
	.globl ep_pad_222
ep_pad_222:
	.space 64
	.section ".text.modal.isra.0!","ax"
	.globl ep_pad_223
ep_pad_223:
	.space 110
	.section ".text.more_core!","ax"
	.globl ep_pad_224
ep_pad_224:
	.space 210
	.section ".text.mp_dsp_ahead_most!","ax"
	.globl ep_pad_225
ep_pad_225:
	.space 148
	.section ".text.mp_dsp_step!","ax"
	.globl ep_pad_226
ep_pad_226:
	.space 164
	.section ".text.mp_forget!","ax"
	.globl ep_pad_227
ep_pad_227:
	.space 58
	.section ".text.mp_on_synth!","ax"
	.globl ep_pad_228
ep_pad_228:
	.space 248
	.section ".text.mp_open!","ax"
	.globl ep_pad_229
ep_pad_229:
	.space 62
	.section ".text.mp_port!","ax"
	.globl ep_pad_230
ep_pad_230:
	.space 44
	.section ".text.mp_render_tick!","ax"
	.globl ep_pad_231
ep_pad_231:
	.space 38
	.section ".text.mp_synth_rate!","ax"
	.globl ep_pad_232
ep_pad_232:
	.space 248
	.section ".text.mp_volume!","ax"
	.globl ep_pad_233
ep_pad_233:
	.space 142
	.section ".text.name_at!","ax"
	.globl ep_pad_234
ep_pad_234:
	.space 8
	.section ".text.namecmp!","ax"
	.globl ep_pad_235
ep_pad_235:
	.space 248
	.section ".text.nearest256!","ax"
	.globl ep_pad_236
ep_pad_236:
	.space 74
	.section ".text.need_bps!","ax"
	.globl ep_pad_237
ep_pad_237:
	.space 168
	.section ".text.net_open!","ax"
	.globl ep_pad_238
ep_pad_238:
	.space 48
	.section ".text.net_reopen!","ax"
	.globl ep_pad_239
ep_pad_239:
	.space 38
	.section ".text.next_name!","ax"
	.globl ep_pad_240
ep_pad_240:
	.space 52
	.section ".text.note!","ax"
	.globl ep_pad_241
ep_pad_241:
	.space 212
	.section ".text.ns_lib_server!","ax"
	.globl ep_pad_242
ep_pad_242:
	.space 154
	.section ".text.ns_open!","ax"
	.globl ep_pad_243
ep_pad_243:
	.space 160
	.section ".text.ns_range_refused!","ax"
	.globl ep_pad_244
ep_pad_244:
	.space 210
	.section ".text.ns_url!","ax"
	.globl ep_pad_245
ep_pad_245:
	.space 246
	.section ".text.number!","ax"
	.globl ep_pad_246
ep_pad_246:
	.space 96
	.section ".text.obj!","ax"
	.globl ep_pad_247
ep_pad_247:
	.space 124
	.section ".text.off.part.0!","ax"
	.globl ep_pad_248
ep_pad_248:
	.space 132
	.section ".text.off_begin!","ax"
	.globl ep_pad_249
ep_pad_249:
	.space 160
	.section ".text.open8!","ax"
	.globl ep_pad_250
ep_pad_250:
	.space 38
	.section ".text.open_any!","ax"
	.globl ep_pad_251
ep_pad_251:
	.space 244
	.section ".text.open_file!","ax"
	.globl ep_pad_252
ep_pad_252:
	.space 76
	.section ".text.open_row!","ax"
	.globl ep_pad_253
ep_pad_253:
	.space 102
	.section ".text.open_url!","ax"
	.globl ep_pad_254
ep_pad_254:
	.space 240
	.section ".text.open_window!","ax"
	.globl ep_pad_255
ep_pad_255:
	.space 80
	.section ".text.opnd_init!","ax"
	.globl ep_pad_256
ep_pad_256:
	.space 240
	.section ".text.ops!","ax"
	.globl ep_pad_257
ep_pad_257:
	.space 52
	.section ".text.ovl_free!","ax"
	.globl ep_pad_258
ep_pad_258:
	.space 234
	.section ".text.ovl_load_aligned!","ax"
	.globl ep_pad_259
ep_pad_259:
	.space 10
	.section ".text.page_library!","ax"
	.globl ep_pad_260
ep_pad_260:
	.space 38
	.section ".text.page_playing!","ax"
	.globl ep_pad_261
ep_pad_261:
	.space 22
	.section ".text.part_read!","ax"
	.globl ep_pad_262
ep_pad_262:
	.space 176
	.section ".text.pat_fill.isra.0!","ax"
	.globl ep_pad_263
ep_pad_263:
	.space 252
	.section ".text.pf_save!","ax"
	.globl ep_pad_264
ep_pad_264:
	.space 242
	.section ".text.pic_begin.part.0!","ax"
	.globl ep_pad_265
ep_pad_265:
	.space 208
	.section ".text.pic_decode!","ax"
	.globl ep_pad_266
ep_pad_266:
	.space 246
	.section ".text.pic_dither!","ax"
	.globl ep_pad_267
ep_pad_267:
	.space 250
	.section ".text.pic_dither_row!","ax"
	.globl ep_pad_268
ep_pad_268:
	.space 174
	.section ".text.pic_pal_free!","ax"
	.globl ep_pad_269
ep_pad_269:
	.space 230
	.section ".text.pic_png_state!","ax"
	.globl ep_pad_270
ep_pad_270:
	.space 170
	.section ".text.picpens_held!","ax"
	.globl ep_pad_271
ep_pad_271:
	.space 246
	.section ".text.place!","ax"
	.globl ep_pad_272
ep_pad_272:
	.space 180
	.section ".text.play!","ax"
	.globl ep_pad_273
ep_pad_273:
	.space 198
	.section ".text.play_chain!","ax"
	.globl ep_pad_274
ep_pad_274:
	.space 222
	.section ".text.play_disk_note!","ax"
	.globl ep_pad_275
ep_pad_275:
	.space 102
	.section ".text.play_give_soon!","ax"
	.globl ep_pad_276
ep_pad_276:
	.space 232
	.section ".text.play_is_live!","ax"
	.globl ep_pad_277
ep_pad_277:
	.space 194
	.section ".text.play_keep_up!","ax"
	.globl ep_pad_278
ep_pad_278:
	.space 134
	.section ".text.play_load!","ax"
	.globl ep_pad_279
ep_pad_279:
	.space 244
	.section ".text.play_load_watch!","ax"
	.globl ep_pad_280
ep_pad_280:
	.space 176
	.section ".text.play_log_stop.part.0!","ax"
	.globl ep_pad_281
ep_pad_281:
	.space 98
	.section ".text.play_ms!","ax"
	.globl ep_pad_282
ep_pad_282:
	.space 224
	.section ".text.play_net_low!","ax"
	.globl ep_pad_283
ep_pad_283:
	.space 184
	.section ".text.play_net_song!","ax"
	.globl ep_pad_284
ep_pad_284:
	.space 174
	.section ".text.play_now!","ax"
	.globl ep_pad_285
ep_pad_285:
	.space 106
	.section ".text.play_open_at!","ax"
	.globl ep_pad_286
ep_pad_286:
	.space 182
	.section ".text.play_pause!","ax"
	.globl ep_pad_287
ep_pad_287:
	.space 204
	.section ".text.play_resume!","ax"
	.globl ep_pad_288
ep_pad_288:
	.space 106
	.section ".text.play_seek!","ax"
	.globl ep_pad_289
ep_pad_289:
	.space 210
	.section ".text.play_start!","ax"
	.globl ep_pad_290
ep_pad_290:
	.space 144
	.section ".text.play_step!","ax"
	.globl ep_pad_291
ep_pad_291:
	.space 34
	.section ".text.play_stop!","ax"
	.globl ep_pad_292
ep_pad_292:
	.space 32
	.section ".text.play_stream_note!","ax"
	.globl ep_pad_293
ep_pad_293:
	.space 188
	.section ".text.play_vol_att!","ax"
	.globl ep_pad_294
ep_pad_294:
	.space 250
	.section ".text.play_wait_ms!","ax"
	.globl ep_pad_295
ep_pad_295:
	.space 96
	.section ".text.play_wants_next!","ax"
	.globl ep_pad_296
ep_pad_296:
	.space 194
	.section ".text.playing_drawn!","ax"
	.globl ep_pad_297
ep_pad_297:
	.space 234
	.section ".text.png_decode_raw!","ax"
	.globl ep_pad_298
ep_pad_298:
	.space 126
	.section ".text.png_raw!","ax"
	.globl ep_pad_299
ep_pad_299:
	.space 114
	.section ".text.png_row_d!","ax"
	.globl ep_pad_300
ep_pad_300:
	.space 236
	.section ".text.png_row_rgb_d!","ax"
	.globl ep_pad_301
ep_pad_301:
	.space 236
	.section ".text.pod_from!","ax"
	.globl ep_pad_302
ep_pad_302:
	.space 122
	.section ".text.pop_label!","ax"
	.globl ep_pad_303
ep_pad_303:
	.space 98
	.section ".text.pop_over!","ax"
	.globl ep_pad_304
ep_pad_304:
	.space 30
	.section ".text.popup_run!","ax"
	.globl ep_pad_305
ep_pad_305:
	.space 118
	.section ".text.prefs_dialog!","ax"
	.globl ep_pad_306
ep_pad_306:
	.space 32
	.section ".text.probe!","ax"
	.globl ep_pad_307
ep_pad_307:
	.space 38
	.section ".text.put24!","ax"
	.globl ep_pad_308
ep_pad_308:
	.space 212
	.section ".text.put_num!","ax"
	.globl ep_pad_309
ep_pad_309:
	.space 60
	.section ".text.q_ms!","ax"
	.globl ep_pad_310
ep_pad_310:
	.space 8
	.section ".text.read_answer!","ax"
	.globl ep_pad_311
ep_pad_311:
	.space 140
	.section ".text.read_folder!","ax"
	.globl ep_pad_312
ep_pad_312:
	.space 250
	.section ".text.redraw_nav!","ax"
	.globl ep_pad_313
ep_pad_313:
	.space 44
	.section ".text.redraw_under!","ax"
	.globl ep_pad_314
ep_pad_314:
	.space 248
	.section ".text.remember_place!","ax"
	.globl ep_pad_315
ep_pad_315:
	.space 226
	.section ".text.resolve!","ax"
	.globl ep_pad_316
ep_pad_316:
	.space 248
	.section ".text.row_at.isra.0!","ax"
	.globl ep_pad_317
ep_pad_317:
	.space 214
	.section ".text.row_few!","ax"
	.globl ep_pad_318
ep_pad_318:
	.space 116
	.section ".text.row_many_soft!","ax"
	.globl ep_pad_319
ep_pad_319:
	.space 170
	.section ".text.row_near!","ax"
	.globl ep_pad_320
ep_pad_320:
	.space 178
	.section ".text.row_y!","ax"
	.globl ep_pad_321
ep_pad_321:
	.space 6
	.section ".text.rows_redraw!","ax"
	.globl ep_pad_322
ep_pad_322:
	.space 250
	.section ".text.rs_run!","ax"
	.globl ep_pad_323
ep_pad_323:
	.space 208
	.section ".text.rsrc_obfix_all!","ax"
	.globl ep_pad_324
ep_pad_324:
	.space 110
	.section ".text.run!","ax"
	.globl ep_pad_325
ep_pad_325:
	.space 126
	.section ".text.sart_step!","ax"
	.globl ep_pad_326
ep_pad_326:
	.space 236
	.section ".text.save_in!","ax"
	.globl ep_pad_327
ep_pad_327:
	.space 200
	.section ".text.save_playlist!","ax"
	.globl ep_pad_328
ep_pad_328:
	.space 128
	.section ".text.sb_adds!","ax"
	.globl ep_pad_329
ep_pad_329:
	.space 162
	.section ".text.sb_reserve!","ax"
	.globl ep_pad_330
ep_pad_330:
	.space 166
	.section ".text.sc_16.constprop.0!","ax"
	.globl ep_pad_331
ep_pad_331:
	.space 174
	.section ".text.sc_row!","ax"
	.globl ep_pad_332
ep_pad_332:
	.space 110
	.section ".text.sc_row_rgb!","ax"
	.globl ep_pad_333
ep_pad_333:
	.space 122
	.section ".text.sc_rows!","ax"
	.globl ep_pad_334
ep_pad_334:
	.space 240
	.section ".text.scale!","ax"
	.globl ep_pad_335
ep_pad_335:
	.space 224
	.section ".text.scr_fmt!","ax"
	.globl ep_pad_336
ep_pad_336:
	.space 74
	.section ".text.scroll_to!","ax"
	.globl ep_pad_337
ep_pad_337:
	.space 208
	.section ".text.seg_fn!","ax"
	.globl ep_pad_338
ep_pad_338:
	.space 226
	.section ".text.send_request!","ax"
	.globl ep_pad_339
ep_pad_339:
	.space 204
	.section ".text.set_button!","ax"
	.globl ep_pad_340
ep_pad_340:
	.space 96
	.section ".text.set_labels!","ax"
	.globl ep_pad_341
ep_pad_341:
	.space 112
	.section ".text.set_popup!","ax"
	.globl ep_pad_342
ep_pad_342:
	.space 100
	.section ".text.set_radio!","ax"
	.globl ep_pad_343
ep_pad_343:
	.space 28
	.section ".text.settings_diskkbs!","ax"
	.globl ep_pad_344
ep_pad_344:
	.space 190
	.section ".text.settings_flush!","ax"
	.globl ep_pad_345
ep_pad_345:
	.space 174
	.section ".text.settings_kept!","ax"
	.globl ep_pad_346
ep_pad_346:
	.space 182
	.section ".text.settings_libplat!","ax"
	.globl ep_pad_347
ep_pad_347:
	.space 88
	.section ".text.settings_load!","ax"
	.globl ep_pad_348
ep_pad_348:
	.space 104
	.section ".text.settings_loadwindow_line!","ax"
	.globl ep_pad_349
ep_pad_349:
	.space 240
	.section ".text.settings_loadwindow_open!","ax"
	.globl ep_pad_350
ep_pad_350:
	.space 196
	.section ".text.settings_midi!","ax"
	.globl ep_pad_351
ep_pad_351:
	.space 204
	.section ".text.settings_miniwindow!","ax"
	.globl ep_pad_352
ep_pad_352:
	.space 220
	.section ".text.settings_set_kept!","ax"
	.globl ep_pad_353
ep_pad_353:
	.space 144
	.section ".text.settings_set_loadwindow_line!","ax"
	.globl ep_pad_354
ep_pad_354:
	.space 192
	.section ".text.settings_set_miniwindow!","ax"
	.globl ep_pad_355
ep_pad_355:
	.space 226
	.section ".text.settings_urlhist!","ax"
	.globl ep_pad_356
ep_pad_356:
	.space 176
	.section ".text.sf_geom_setup!","ax"
	.globl ep_pad_357
ep_pad_357:
	.space 38
	.section ".text.shead_parse!","ax"
	.globl ep_pad_358
ep_pad_358:
	.space 130
	.section ".text.show_info!","ax"
	.globl ep_pad_359
ep_pad_359:
	.space 236
	.section ".text.show_page!","ax"
	.globl ep_pad_360
ep_pad_360:
	.space 178
	.section ".text.show_path!","ax"
	.globl ep_pad_361
ep_pad_361:
	.space 86
	.section ".text.skip_by!","ax"
	.globl ep_pad_362
ep_pad_362:
	.space 130
	.section ".text.small_text!","ax"
	.globl ep_pad_363
ep_pad_363:
	.space 2
	.section ".text.snap!","ax"
	.globl ep_pad_364
ep_pad_364:
	.space 38
	.section ".text.sncmd_reamp!","ax"
	.globl ep_pad_365
ep_pad_365:
	.space 180
	.section ".text.snd_connect!","ax"
	.globl ep_pad_366
ep_pad_366:
	.space 96
	.section ".text.snd_dac_back!","ax"
	.globl ep_pad_367
ep_pad_367:
	.space 248
	.section ".text.snd_dsp_out!","ax"
	.globl ep_pad_368
ep_pad_368:
	.space 22
	.section ".text.snd_gain_of!","ax"
	.globl ep_pad_369
ep_pad_369:
	.space 62
	.section ".text.snd_give!","ax"
	.globl ep_pad_370
ep_pad_370:
	.space 250
	.section ".text.snd_mfp_note!","ax"
	.globl ep_pad_371
ep_pad_371:
	.space 30
	.section ".text.snd_open_to.part.0!","ax"
	.globl ep_pad_372
ep_pad_372:
	.space 12
	.section ".text.snd_rate_dsp!","ax"
	.globl ep_pad_373
ep_pad_373:
	.space 194
	.section ".text.snd_set_att!","ax"
	.globl ep_pad_374
ep_pad_374:
	.space 10
	.section ".text.snd_take!","ax"
	.globl ep_pad_375
ep_pad_375:
	.space 248
	.section ".text.snd_vol_att!","ax"
	.globl ep_pad_376
ep_pad_376:
	.space 218
	.section ".text.snd_xb_wrote!","ax"
	.globl ep_pad_377
ep_pad_377:
	.space 170
	.section ".text.state!","ax"
	.globl ep_pad_378
ep_pad_378:
	.space 208
	.section ".text.step!","ax"
	.globl ep_pad_379
ep_pad_379:
	.space 44
	.section ".text.stop!","ax"
	.globl ep_pad_380
ep_pad_380:
	.space 104
	.section ".text.strcasecmp!","ax"
	.globl ep_pad_381
ep_pad_381:
	.space 28
	.section ".text.strncasecmp!","ax"
	.globl ep_pad_382
ep_pad_382:
	.space 146
	.section ".text.strpbrk!","ax"
	.globl ep_pad_383
ep_pad_383:
	.space 192
	.section ".text.strtol!","ax"
	.globl ep_pad_384
ep_pad_384:
	.space 142
	.section ".text.strtoul!","ax"
	.globl ep_pad_385
ep_pad_385:
	.space 224
	.section ".text.sub_fn!","ax"
	.globl ep_pad_386
ep_pad_386:
	.space 250
	.section ".text.sup_install!","ax"
	.globl ep_pad_387
ep_pad_387:
	.space 220
	.section ".text.sup_nested!","ax"
	.globl ep_pad_388
ep_pad_388:
	.space 14
	.section ".text.sup_put24!","ax"
	.globl ep_pad_389
ep_pad_389:
	.space 166
	.section ".text.swap_el!","ax"
	.globl ep_pad_390
ep_pad_390:
	.space 176
	.section ".text.syn_run!","ax"
	.globl ep_pad_391
ep_pad_391:
	.space 110
	.section ".text.synth_give!","ax"
	.globl ep_pad_392
ep_pad_392:
	.space 232
	.section ".text.sys_form!","ax"
	.globl ep_pad_393
ep_pad_393:
	.space 140
	.section ".text.take!","ax"
	.globl ep_pad_394
ep_pad_394:
	.space 152
	.section ".text.tc_next.part.0!","ax"
	.globl ep_pad_395
ep_pad_395:
	.space 200
	.section ".text.ted!","ax"
	.globl ep_pad_396
ep_pad_396:
	.space 148
	.section ".text.term_app!","ax"
	.globl ep_pad_397
ep_pad_397:
	.space 26
	.section ".text.term_c!","ax"
	.globl ep_pad_398
ep_pad_398:
	.space 190
	.section ".text.term_install!","ax"
	.globl ep_pad_399
ep_pad_399:
	.space 226
	.section ".text.text_b!","ax"
	.globl ep_pad_400
ep_pad_400:
	.space 132
	.section ".text.text_c!","ax"
	.globl ep_pad_401
ep_pad_401:
	.space 200
	.section ".text.text_font!","ax"
	.globl ep_pad_402
ep_pad_402:
	.space 24
	.section ".text.text_fx!","ax"
	.globl ep_pad_403
ep_pad_403:
	.space 162
	.section ".text.text_plain!","ax"
	.globl ep_pad_404
ep_pad_404:
	.space 194
	.section ".text.text_self_or_bad!","ax"
	.globl ep_pad_405
ep_pad_405:
	.space 150
	.section ".text.text_size_back!","ax"
	.globl ep_pad_406
ep_pad_406:
	.space 146
	.section ".text.tls_ovl_load!","ax"
	.globl ep_pad_407
ep_pad_407:
	.space 218
	.section ".text.too_big.constprop.0!","ax"
	.globl ep_pad_408
ep_pad_408:
	.space 114
	.section ".text.tp_colours!","ax"
	.globl ep_pad_409
ep_pad_409:
	.space 204
	.section ".text.tp_vol_at!","ax"
	.globl ep_pad_410
ep_pad_410:
	.space 108
	.section ".text.track!","ax"
	.globl ep_pad_411
ep_pad_411:
	.space 228
	.section ".text.turn!","ax"
	.globl ep_pad_412
ep_pad_412:
	.space 146
	.section ".text.uh_used!","ax"
	.globl ep_pad_413
ep_pad_413:
	.space 76
	.section ".text.uni_to_atari!","ax"
	.globl ep_pad_414
ep_pad_414:
	.space 220
	.section ".text.url_dialog!","ax"
	.globl ep_pad_415
ep_pad_415:
	.space 164
	.section ".text.url_parse!","ax"
	.globl ep_pad_416
ep_pad_416:
	.space 48
	.section ".text.vp_cpu!","ax"
	.globl ep_pad_417
ep_pad_417:
	.space 52
	.section ".text.vp_dsp_spare!","ax"
	.globl ep_pad_418
ep_pad_418:
	.space 104
	.section ".text.vp_halt.part.0!","ax"
	.globl ep_pad_419
ep_pad_419:
	.space 180
	.section ".text.vp_on_dsp!","ax"
	.globl ep_pad_420
ep_pad_420:
	.space 230
	.section ".text.vp_open!","ax"
	.globl ep_pad_421
ep_pad_421:
	.space 230
	.section ".text.vp_step!","ax"
	.globl ep_pad_422
ep_pad_422:
	.space 186
	.section ".text.vp_tick_us!","ax"
	.globl ep_pad_423
ep_pad_423:
	.space 248
	.section ".text.vp_volume!","ax"
	.globl ep_pad_424
ep_pad_424:
	.space 232
	.section ".text.vqt_attributes!","ax"
	.globl ep_pad_425
ep_pad_425:
	.space 164
	.section ".text.vsf_style!","ax"
	.globl ep_pad_426
ep_pad_426:
	.space 224
	.section ".text.wait_idle!","ax"
	.globl ep_pad_427
ep_pad_427:
	.space 244
	.section ".text.web_from!","ax"
	.globl ep_pad_428
ep_pad_428:
	.space 50
	.section ".text.win_paint_some!","ax"
	.globl ep_pad_429
ep_pad_429:
	.space 168
	.section ".text.ym_begin!","ax"
	.globl ep_pad_430
ep_pad_430:
	.space 252
	.section ".text.zr_read!","ax"
	.globl ep_pad_431
ep_pad_431:
	.space 102
	.section ".rodata.CSWTCH.1987!","a"
	.globl ep_pad_432
ep_pad_432:
	.space 44
	.section ".rodata.CSWTCH.676!","a"
	.globl ep_pad_433
ep_pad_433:
	.space 200
	.section ".rodata.add_types!","a"
	.globl ep_pad_434
ep_pad_434:
	.space 248
	.section ".rodata.bh_tp!","a"
	.globl ep_pad_435
ep_pad_435:
	.space 244
	.section ".rodata.c6_of!","a"
	.globl ep_pad_436
ep_pad_436:
	.space 64
	.section ".rodata.cpu_cf_alert!","a"
	.globl ep_pad_437
ep_pad_437:
	.space 154
	.section ".rodata.dsp_dither_prog_ext!","a"
	.globl ep_pad_438
ep_pad_438:
	.space 80
	.section ".rodata.dsp_gms_prog_ext!","a"
	.globl ep_pad_439
ep_pad_439:
	.space 240
	.section ".rodata.dsp_mp3_prog_ext!","a"
	.globl ep_pad_440
ep_pad_440:
	.space 168
	.section ".rodata.dsp_png_prog_ext!","a"
	.globl ep_pad_441
ep_pad_441:
	.space 248
	.section ".rodata.dspjpeg_port!","a"
	.globl ep_pad_442
ep_pad_442:
	.space 224
	.section ".rodata.dspjpeg_port_jpeg!","a"
	.globl ep_pad_443
ep_pad_443:
	.space 252
	.section ".rodata.emask!","a"
	.globl ep_pad_444
ep_pad_444:
	.space 228
	.section ".rodata.gaps.10!","a"
	.globl ep_pad_445
ep_pad_445:
	.space 32
	.section ".rodata.gnote.10!","a"
	.globl ep_pad_446
ep_pad_446:
	.space 123
	.section ".rodata.gnote.2!","a"
	.globl ep_pad_447
ep_pad_447:
	.space 127
	.section ".rodata.host!","a"
	.globl ep_pad_448
ep_pad_448:
	.space 252
	.section ".rodata.info.str1.1!","a"
	.globl ep_pad_449
ep_pad_449:
	.space 32
	.section ".rodata.knote.6!","a"
	.globl ep_pad_450
ep_pad_450:
	.space 190
	.section ".rodata.ldnote.14!","a"
	.globl ep_pad_451
ep_pad_451:
	.space 172
	.section ".rodata.lit_c.1!","a"
	.globl ep_pad_452
ep_pad_452:
	.space 250
	.section ".rodata.loadw_open.str1.1!","a"
	.globl ep_pad_453
ep_pad_453:
	.space 64
	.section ".rodata.lplat_lab!","a"
	.globl ep_pad_454
ep_pad_454:
	.space 248
	.section ".rodata.m3u_add.str1.1!","a"
	.globl ep_pad_455
ep_pad_455:
	.space 135
	.section ".rodata.m3u_rel.str1.1!","a"
	.globl ep_pad_456
ep_pad_456:
	.space 255
	.section ".rodata.m_file!","a"
	.globl ep_pad_457
ep_pad_457:
	.space 244
	.section ".rodata.m_view!","a"
	.globl ep_pad_458
ep_pad_458:
	.space 244
	.section ".rodata.mnote.7!","a"
	.globl ep_pad_459
ep_pad_459:
	.space 161
	.section ".rodata.mp3_info_toc.str1.1!","a"
	.globl ep_pad_460
ep_pad_460:
	.space 1
	.section ".rodata.mwnote.13!","a"
	.globl ep_pad_461
ep_pad_461:
	.space 182
	.section ".rodata.order.0!","a"
	.globl ep_pad_462
ep_pad_462:
	.space 252
	.section ".rodata.pages.0!","a"
	.globl ep_pad_463
ep_pad_463:
	.space 3
	.section ".rodata.pcm_probe.str1.1!","a"
	.globl ep_pad_464
ep_pad_464:
	.space 1
	.section ".rodata.pen.1!","a"
	.globl ep_pad_465
ep_pad_465:
	.space 249
	.section ".rodata.pls_read.str1.1!","a"
	.globl ep_pad_466
ep_pad_466:
	.space 3
	.section ".rodata.prog_dither!","a"
	.globl ep_pad_467
ep_pad_467:
	.space 252
	.section ".rodata.prog_png!","a"
	.globl ep_pad_468
ep_pad_468:
	.space 236
	.section ".rodata.r.16!","a"
	.globl ep_pad_469
ep_pad_469:
	.space 238
	.section ".rodata.redraw_in.str1.1!","a"
	.globl ep_pad_470
ep_pad_470:
	.space 229
	.section ".rodata.rev8!","a"
	.globl ep_pad_471
ep_pad_471:
	.space 1
	.section ".rodata.save_types!","a"
	.globl ep_pad_472
ep_pad_472:
	.space 216
	.section ".rodata.sizes.0!","a"
	.globl ep_pad_473
ep_pad_473:
	.space 232
	.section ".rodata.skip_small!","a"
	.globl ep_pad_474
ep_pad_474:
	.space 80
	.section ".rodata.snote.12!","a"
	.globl ep_pad_475
ep_pad_475:
	.space 208
	.section ".rodata.snote.5!","a"
	.globl ep_pad_476
ep_pad_476:
	.space 150
	.section ".rodata.status_again.str1.1!","a"
	.globl ep_pad_477
ep_pad_477:
	.space 252
	.section ".rodata.std_pal!","a"
	.globl ep_pad_478
ep_pad_478:
	.space 144
	.section ".rodata.steps.0!","a"
	.globl ep_pad_479
ep_pad_479:
	.space 216
	.section ".rodata.tp_draw.str1.1!","a"
	.globl ep_pad_480
ep_pad_480:
	.space 248
	.section ".rodata.v48.1!","a"
	.globl ep_pad_481
ep_pad_481:
	.space 240
	.section ".rodata.vol_att!","a"
	.globl ep_pad_482
ep_pad_482:
	.space 232
	.section ".data.!","aw"
	.globl ep_pad_483
ep_pad_483:
	.space 252
	.section ".data.bad.0!","aw"
	.globl ep_pad_484
ep_pad_484:
	.space 254
	.section ".data.busy_now!","aw"
	.globl ep_pad_485
ep_pad_485:
	.space 252
	.section ".data.cf.9!","aw"
	.globl ep_pad_486
ep_pad_486:
	.space 252
	.section ".data.cpu_kind!","aw"
	.globl ep_pad_487
ep_pad_487:
	.space 2
	.section ".data.cur_fill!","aw"
	.globl ep_pad_488
ep_pad_488:
	.space 254
	.section ".data.cur_font!","aw"
	.globl ep_pad_489
ep_pad_489:
	.space 2
	.section ".data.cur_fx!","aw"
	.globl ep_pad_490
ep_pad_490:
	.space 254
	.section ".data.cur_h!","aw"
	.globl ep_pad_491
ep_pad_491:
	.space 2
	.section ".data.cur_line!","aw"
	.globl ep_pad_492
ep_pad_492:
	.space 254
	.section ".data.cur_pat!","aw"
	.globl ep_pad_493
ep_pad_493:
	.space 2
	.section ".data.cur_tcol!","aw"
	.globl ep_pad_494
ep_pad_494:
	.space 254
	.section ".data.cw!","aw"
	.globl ep_pad_495
ep_pad_495:
	.space 2
	.section ".data.def!","aw"
	.globl ep_pad_496
ep_pad_496:
	.space 112
	.section ".data.e.8!","aw"
	.globl ep_pad_497
ep_pad_497:
	.space 2
	.section ".data.fh_!","aw"
	.globl ep_pad_498
ep_pad_498:
	.space 2
	.section ".data.fp_cur!","aw"
	.globl ep_pad_499
ep_pad_499:
	.space 252
	.section ".data.gsdbusy!","aw"
	.globl ep_pad_500
ep_pad_500:
	.space 252
	.section ".data.http_upload_buf!","aw"
	.globl ep_pad_501
ep_pad_501:
	.space 252
	.section ".data.http_user_agent!","aw"
	.globl ep_pad_502
ep_pad_502:
	.space 212
	.section ".data.hz_at.4!","aw"
	.globl ep_pad_503
ep_pad_503:
	.space 252
	.section ".data.ipl_user!","aw"
	.globl ep_pad_504
ep_pad_504:
	.space 2
	.section ".data.k.9!","aw"
	.globl ep_pad_505
ep_pad_505:
	.space 254
	.section ".data.keep_under!","aw"
	.globl ep_pad_506
ep_pad_506:
	.space 254
	.section ".data.kept_size!","aw"
	.globl ep_pad_507
ep_pad_507:
	.space 252
	.section ".data.known.0!","aw"
	.globl ep_pad_508
ep_pad_508:
	.space 250
	.section ".data.libacct!","aw"
	.globl ep_pad_509
ep_pad_509:
	.space 164
	.section ".data.log_h!","aw"
	.globl ep_pad_510
ep_pad_510:
	.space 252
	.section ".data.lw!","aw"
	.globl ep_pad_511
ep_pad_511:
	.space 254
	.section ".data.m3u_extinf_secs!","aw"
	.globl ep_pad_512
ep_pad_512:
	.space 250
	.section ".data.ml_app_version!","aw"
	.globl ep_pad_513
ep_pad_513:
	.space 244
	.section ".data.name.6!","aw"
	.globl ep_pad_514
ep_pad_514:
	.space 30
	.section ".data.net_sendbuf!","aw"
	.globl ep_pad_515
ep_pad_515:
	.space 4
	.section ".data.pic_dsp_png_min!","aw"
	.globl ep_pad_516
ep_pad_516:
	.space 248
	.section ".data.plain.1!","aw"
	.globl ep_pad_517
ep_pad_517:
	.space 252
	.section ".data.room_guard!","aw"
	.globl ep_pad_518
ep_pad_518:
	.space 252
	.section ".data.s_aln!","aw"
	.globl ep_pad_519
ep_pad_519:
	.space 252
	.section ".data.said.0!","aw"
	.globl ep_pad_520
ep_pad_520:
	.space 252
	.section ".data.snd_ext_pre!","aw"
	.globl ep_pad_521
ep_pad_521:
	.space 254
	.section ".data.syn_cpu!","aw"
	.globl ep_pad_522
ep_pad_522:
	.space 252
	.section ".data.tabs!","aw"
	.globl ep_pad_523
ep_pad_523:
	.space 176
	.section ".data.tp_skip_drawn!","aw"
	.globl ep_pad_524
ep_pad_524:
	.space 252
	.section ".data.urlhist!","aw"
	.globl ep_pad_525
ep_pad_525:
	.space 244
	.section ".data.uy.15!","aw"
	.globl ep_pad_526
ep_pad_526:
	.space 252
	.section ".data.vol_att!","aw"
	.globl ep_pad_527
ep_pad_527:
	.space 252
	.section ".data.vol_due!","aw"
	.globl ep_pad_528
ep_pad_528:
	.space 252
	.section ".data.xs_end_at!","aw"
	.globl ep_pad_529
ep_pad_529:
	.space 68
	.section ".bss.L!","aw",@nobits
	.globl ep_pad_530
ep_pad_530:
	.space 248
	.section ".bss.acc_own_want!","aw",@nobits
	.globl ep_pad_531
ep_pad_531:
	.space 244
	.section ".bss.aes_hosts!","aw",@nobits
	.globl ep_pad_532
ep_pad_532:
	.space 252
	.section ".bss.b.1!","aw",@nobits
	.globl ep_pad_533
ep_pad_533:
	.space 24
	.section ".bss.b_btn!","aw",@nobits
	.globl ep_pad_534
ep_pad_534:
	.space 32
	.section ".bss.back_prg!","aw",@nobits
	.globl ep_pad_535
ep_pad_535:
	.space 56
	.section ".bss.bar!","aw",@nobits
	.globl ep_pad_536
ep_pad_536:
	.space 64
	.section ".bss.bar_h!","aw",@nobits
	.globl ep_pad_537
ep_pad_537:
	.space 254
	.section ".bss.bar_w!","aw",@nobits
	.globl ep_pad_538
ep_pad_538:
	.space 250
	.section ".bss.base_ms!","aw",@nobits
	.globl ep_pad_539
ep_pad_539:
	.space 252
	.section ".bss.bend.2!","aw",@nobits
	.globl ep_pad_540
ep_pad_540:
	.space 224
	.section ".bss.blk!","aw",@nobits
	.globl ep_pad_541
ep_pad_541:
	.space 252
	.section ".bss.blocks_!","aw",@nobits
	.globl ep_pad_542
ep_pad_542:
	.space 252
	.section ".bss.budget_us!","aw",@nobits
	.globl ep_pad_543
ep_pad_543:
	.space 252
	.section ".bss.buf.0!","aw",@nobits
	.globl ep_pad_544
ep_pad_544:
	.space 8
	.section ".bss.cd_hook!","aw",@nobits
	.globl ep_pad_545
ep_pad_545:
	.space 252
	.section ".bss.clip_now!","aw",@nobits
	.globl ep_pad_546
ep_pad_546:
	.space 8
	.section ".bss.cmp_hz!","aw",@nobits
	.globl ep_pad_547
ep_pad_547:
	.space 248
	.section ".bss.cmp_lin!","aw",@nobits
	.globl ep_pad_548
ep_pad_548:
	.space 244
	.section ".bss.cmp_mid!","aw",@nobits
	.globl ep_pad_549
ep_pad_549:
	.space 252
	.section ".bss.cmp_pcm!","aw",@nobits
	.globl ep_pad_550
ep_pad_550:
	.space 10
	.section ".bss.cmp_tick_ok!","aw",@nobits
	.globl ep_pad_551
ep_pad_551:
	.space 250
	.section ".bss.conn_flowing!","aw",@nobits
	.globl ep_pad_552
ep_pad_552:
	.space 252
	.section ".bss.conn_hosts_path!","aw",@nobits
	.globl ep_pad_553
ep_pad_553:
	.space 56
	.section ".bss.cpu080_probe!","aw",@nobits
	.globl ep_pad_554
ep_pad_554:
	.space 242
	.section ".bss.cpu_bpl!","aw",@nobits
	.globl ep_pad_555
ep_pad_555:
	.space 2
	.section ".bss.crash_slot!","aw",@nobits
	.globl ep_pad_556
ep_pad_556:
	.space 252
	.section ".bss.cvt8!","aw",@nobits
	.globl ep_pad_557
ep_pad_557:
	.space 254
	.section ".bss.cw_!","aw",@nobits
	.globl ep_pad_558
ep_pad_558:
	.space 254
	.section ".bss.d_lkbps!","aw",@nobits
	.globl ep_pad_559
ep_pad_559:
	.space 162
	.section ".bss.d_lstate!","aw",@nobits
	.globl ep_pad_560
ep_pad_560:
	.space 166
	.section ".bss.d_mid!","aw",@nobits
	.globl ep_pad_561
ep_pad_561:
	.space 254
	.section ".bss.dac_mute!","aw",@nobits
	.globl ep_pad_562
ep_pad_562:
	.space 248
	.section ".bss.def!","aw",@nobits
	.globl ep_pad_563
ep_pad_563:
	.space 252
	.section ".bss.diskkbs!","aw",@nobits
	.globl ep_pad_564
ep_pad_564:
	.space 248
	.section ".bss.dlg_badge!","aw",@nobits
	.globl ep_pad_565
ep_pad_565:
	.space 252
	.section ".bss.done.0!","aw",@nobits
	.globl ep_pad_566
ep_pad_566:
	.space 250
	.section ".bss.done.5!","aw",@nobits
	.globl ep_pad_567
ep_pad_567:
	.space 248
	.section ".bss.dp_state!","aw",@nobits
	.globl ep_pad_568
ep_pad_568:
	.space 244
	.section ".bss.dsp_check_was!","aw",@nobits
	.globl ep_pad_569
ep_pad_569:
	.space 248
	.section ".bss.dspgms_noplay!","aw",@nobits
	.globl ep_pad_570
ep_pad_570:
	.space 252
	.section ".bss.dw!","aw",@nobits
	.globl ep_pad_571
ep_pad_571:
	.space 250
	.section ".bss.emu_win!","aw",@nobits
	.globl ep_pad_572
ep_pad_572:
	.space 224
	.section ".bss.ended!","aw",@nobits
	.globl ep_pad_573
ep_pad_573:
	.space 252
	.section ".bss.f_r!","aw",@nobits
	.globl ep_pad_574
ep_pad_574:
	.space 254
	.section ".bss.f_w!","aw",@nobits
	.globl ep_pad_575
ep_pad_575:
	.space 254
	.section ".bss.fbuf!","aw",@nobits
	.globl ep_pad_576
ep_pad_576:
	.space 252
	.section ".bss.fed_at!","aw",@nobits
	.globl ep_pad_577
ep_pad_577:
	.space 252
	.section ".bss.feeding!","aw",@nobits
	.globl ep_pad_578
ep_pad_578:
	.space 252
	.section ".bss.fig_c!","aw",@nobits
	.globl ep_pad_579
ep_pad_579:
	.space 254
	.section ".bss.fig_x!","aw",@nobits
	.globl ep_pad_580
ep_pad_580:
	.space 238
	.section ".bss.fill_last!","aw",@nobits
	.globl ep_pad_581
ep_pad_581:
	.space 252
	.section ".bss.first_!","aw",@nobits
	.globl ep_pad_582
ep_pad_582:
	.space 206
	.section ".bss.fn!","aw",@nobits
	.globl ep_pad_583
ep_pad_583:
	.space 128
	.section ".bss.foot_y!","aw",@nobits
	.globl ep_pad_584
ep_pad_584:
	.space 190
	.section ".bss.frac!","aw",@nobits
	.globl ep_pad_585
ep_pad_585:
	.space 252
	.section ".bss.fs!","aw",@nobits
	.globl ep_pad_586
ep_pad_586:
	.space 126
	.section ".bss.gem_screen_held!","aw",@nobits
	.globl ep_pad_587
ep_pad_587:
	.space 252
	.section ".bss.gms_playing!","aw",@nobits
	.globl ep_pad_588
ep_pad_588:
	.space 244
	.section ".bss.got_total!","aw",@nobits
	.globl ep_pad_589
ep_pad_589:
	.space 244
	.section ".bss.gsd_fault!","aw",@nobits
	.globl ep_pad_590
ep_pad_590:
	.space 252
	.section ".bss.gsd_judged!","aw",@nobits
	.globl ep_pad_591
ep_pad_591:
	.space 244
	.section ".bss.gsd_skip_mark!","aw",@nobits
	.globl ep_pad_592
ep_pad_592:
	.space 248
	.section ".bss.gsdtest!","aw",@nobits
	.globl ep_pad_593
ep_pad_593:
	.space 152
	.section ".bss.has_dsp!","aw",@nobits
	.globl ep_pad_594
ep_pad_594:
	.space 252
	.section ".bss.hd!","aw",@nobits
	.globl ep_pad_595
ep_pad_595:
	.space 252
	.section ".bss.heard_at!","aw",@nobits
	.globl ep_pad_596
ep_pad_596:
	.space 252
	.section ".bss.held!","aw",@nobits
	.globl ep_pad_597
ep_pad_597:
	.space 254
	.section ".bss.hooked!","aw",@nobits
	.globl ep_pad_598
ep_pad_598:
	.space 2
	.section ".bss.host!","aw",@nobits
	.globl ep_pad_599
ep_pad_599:
	.space 138
	.section ".bss.http_kept!","aw",@nobits
	.globl ep_pad_600
ep_pad_600:
	.space 232
	.section ".bss.http_progress!","aw",@nobits
	.globl ep_pad_601
ep_pad_601:
	.space 28
	.section ".bss.inf!","aw",@nobits
	.globl ep_pad_602
ep_pad_602:
	.space 132
	.section ".bss.info.1!","aw",@nobits
	.globl ep_pad_603
ep_pad_603:
	.space 224
	.section ".bss.io_b3!","aw",@nobits
	.globl ep_pad_604
ep_pad_604:
	.space 252
	.section ".bss.is080!","aw",@nobits
	.globl ep_pad_605
ep_pad_605:
	.space 252
	.section ".bss.k_fwd!","aw",@nobits
	.globl ep_pad_606
ep_pad_606:
	.space 236
	.section ".bss.kept_name!","aw",@nobits
	.globl ep_pad_607
ep_pad_607:
	.space 192
	.section ".bss.klist_saved!","aw",@nobits
	.globl ep_pad_608
ep_pad_608:
	.space 248
	.section ".bss.lab_x!","aw",@nobits
	.globl ep_pad_609
ep_pad_609:
	.space 218
	.section ".bss.late_!","aw",@nobits
	.globl ep_pad_610
ep_pad_610:
	.space 252
	.section ".bss.late_now!","aw",@nobits
	.globl ep_pad_611
ep_pad_611:
	.space 248
	.section ".bss.ld_vu!","aw",@nobits
	.globl ep_pad_612
ep_pad_612:
	.space 244
	.section ".bss.ld_was!","aw",@nobits
	.globl ep_pad_613
ep_pad_613:
	.space 8
	.section ".bss.ldwin!","aw",@nobits
	.globl ep_pad_614
ep_pad_614:
	.space 252
	.section ".bss.ldwin_saved!","aw",@nobits
	.globl ep_pad_615
ep_pad_615:
	.space 184
	.section ".bss.len_ms!","aw",@nobits
	.globl ep_pad_616
ep_pad_616:
	.space 252
	.section ".bss.lg_work!","aw",@nobits
	.globl ep_pad_617
ep_pad_617:
	.space 248
	.section ".bss.libplat!","aw",@nobits
	.globl ep_pad_618
ep_pad_618:
	.space 244
	.section ".bss.line!","aw",@nobits
	.globl ep_pad_619
ep_pad_619:
	.space 252
	.section ".bss.list_keys!","aw",@nobits
	.globl ep_pad_620
ep_pad_620:
	.space 252
	.section ".bss.log_h_for!","aw",@nobits
	.globl ep_pad_621
ep_pad_621:
	.space 244
	.section ".bss.lp_turn!","aw",@nobits
	.globl ep_pad_622
ep_pad_622:
	.space 248
	.section ".bss.lw_work!","aw",@nobits
	.globl ep_pad_623
ep_pad_623:
	.space 248
	.section ".bss.m3u_extinf!","aw",@nobits
	.globl ep_pad_624
ep_pad_624:
	.space 4
	.section ".bss.making!","aw",@nobits
	.globl ep_pad_625
ep_pad_625:
	.space 248
	.section ".bss.map_rgb!","aw",@nobits
	.globl ep_pad_626
ep_pad_626:
	.space 250
	.section ".bss.mem!","aw",@nobits
	.globl ep_pad_627
ep_pad_627:
	.space 252
	.section ".bss.mem_cap!","aw",@nobits
	.globl ep_pad_628
ep_pad_628:
	.space 252
	.section ".bss.mem_n!","aw",@nobits
	.globl ep_pad_629
ep_pad_629:
	.space 252
	.section ".bss.met!","aw",@nobits
	.globl ep_pad_630
ep_pad_630:
	.space 176
	.section ".bss.met_x!","aw",@nobits
	.globl ep_pad_631
ep_pad_631:
	.space 254
	.section ".bss.mfp_now!","aw",@nobits
	.globl ep_pad_632
ep_pad_632:
	.space 250
	.section ".bss.midi_out!","aw",@nobits
	.globl ep_pad_633
ep_pad_633:
	.space 252
	.section ".bss.minf!","aw",@nobits
	.globl ep_pad_634
ep_pad_634:
	.space 128
	.section ".bss.mint!","aw",@nobits
	.globl ep_pad_635
ep_pad_635:
	.space 254
	.section ".bss.mode8!","aw",@nobits
	.globl ep_pad_636
ep_pad_636:
	.space 4
	.section ".bss.msg.0!","aw",@nobits
	.globl ep_pad_637
ep_pad_637:
	.space 240
	.section ".bss.mx!","aw",@nobits
	.globl ep_pad_638
ep_pad_638:
	.space 240
	.section ".bss.n.0!","aw",@nobits
	.globl ep_pad_639
ep_pad_639:
	.space 232
	.section ".bss.named!","aw",@nobits
	.globl ep_pad_640
ep_pad_640:
	.space 252
	.section ".bss.net_lib!","aw",@nobits
	.globl ep_pad_641
ep_pad_641:
	.space 248
	.section ".bss.net_sendbuf_got!","aw",@nobits
	.globl ep_pad_642
ep_pad_642:
	.space 252
	.section ".bss.net_url!","aw",@nobits
	.globl ep_pad_643
ep_pad_643:
	.space 244
	.section ".bss.next_at!","aw",@nobits
	.globl ep_pad_644
ep_pad_644:
	.space 252
	.section ".bss.nice_said!","aw",@nobits
	.globl ep_pad_645
ep_pad_645:
	.space 248
	.section ".bss.nrows!","aw",@nobits
	.globl ep_pad_646
ep_pad_646:
	.space 252
	.section ".bss.nw_t0!","aw",@nobits
	.globl ep_pad_647
ep_pad_647:
	.space 232
	.section ".bss.o_lsign!","aw",@nobits
	.globl ep_pad_648
ep_pad_648:
	.space 250
	.section ".bss.on!","aw",@nobits
	.globl ep_pad_649
ep_pad_649:
	.space 252
	.section ".bss.out_n!","aw",@nobits
	.globl ep_pad_650
ep_pad_650:
	.space 252
	.section ".bss.ov!","aw",@nobits
	.globl ep_pad_651
ep_pad_651:
	.space 252
	.section ".bss.p!","aw",@nobits
	.globl ep_pad_652
ep_pad_652:
	.space 130
	.section ".bss.p.3!","aw",@nobits
	.globl ep_pad_653
ep_pad_653:
	.space 70
	.section ".bss.pal!","aw",@nobits
	.globl ep_pad_654
ep_pad_654:
	.space 244
	.section ".bss.pal_made!","aw",@nobits
	.globl ep_pad_655
ep_pad_655:
	.space 252
	.section ".bss.part_us_now!","aw",@nobits
	.globl ep_pad_656
ep_pad_656:
	.space 248
	.section ".bss.path!","aw",@nobits
	.globl ep_pad_657
ep_pad_657:
	.space 76
	.section ".bss.pcm_dry!","aw",@nobits
	.globl ep_pad_658
ep_pad_658:
	.space 254
	.section ".bss.pcm_sil!","aw",@nobits
	.globl ep_pad_659
ep_pad_659:
	.space 240
	.section ".bss.pcmbuf!","aw",@nobits
	.globl ep_pad_660
ep_pad_660:
	.space 8
	.section ".bss.pending!","aw",@nobits
	.globl ep_pad_661
ep_pad_661:
	.space 224
	.section ".bss.pf_flush!","aw",@nobits
	.globl ep_pad_662
ep_pad_662:
	.space 252
	.section ".bss.play_busy_turn!","aw",@nobits
	.globl ep_pad_663
ep_pad_663:
	.space 252
	.section ".bss.pod_on!","aw",@nobits
	.globl ep_pad_664
ep_pad_664:
	.space 244
	.section ".bss.pool!","aw",@nobits
	.globl ep_pad_665
ep_pad_665:
	.space 252
	.section ".bss.pool_words!","aw",@nobits
	.globl ep_pad_666
ep_pad_666:
	.space 252
	.section ".bss.port!","aw",@nobits
	.globl ep_pad_667
ep_pad_667:
	.space 252
	.section ".bss.pos0!","aw",@nobits
	.globl ep_pad_668
ep_pad_668:
	.space 252
	.section ".bss.pre_reset!","aw",@nobits
	.globl ep_pad_669
ep_pad_669:
	.space 240
	.section ".bss.prg!","aw",@nobits
	.globl ep_pad_670
ep_pad_670:
	.space 36
	.section ".bss.prog.3!","aw",@nobits
	.globl ep_pad_671
ep_pad_671:
	.space 240
	.section ".bss.pts8!","aw",@nobits
	.globl ep_pad_672
ep_pad_672:
	.space 248
	.section ".bss.pw_seen!","aw",@nobits
	.globl ep_pad_673
ep_pad_673:
	.space 172
	.section ".bss.q_bps!","aw",@nobits
	.globl ep_pad_674
ep_pad_674:
	.space 252
	.section ".bss.range_from!","aw",@nobits
	.globl ep_pad_675
ep_pad_675:
	.space 252
	.section ".bss.raw!","aw",@nobits
	.globl ep_pad_676
ep_pad_676:
	.space 252
	.section ".bss.resume_path!","aw",@nobits
	.globl ep_pad_677
ep_pad_677:
	.space 252
	.section ".bss.ring8_own!","aw",@nobits
	.globl ep_pad_678
ep_pad_678:
	.space 252
	.section ".bss.ring_own!","aw",@nobits
	.globl ep_pad_679
ep_pad_679:
	.space 248
	.section ".bss.roe_!","aw",@nobits
	.globl ep_pad_680
ep_pad_680:
	.space 252
	.section ".bss.row_y!","aw",@nobits
	.globl ep_pad_681
ep_pad_681:
	.space 248
	.section ".bss.rows.3!","aw",@nobits
	.globl ep_pad_682
ep_pad_682:
	.space 222
	.section ".bss.rp!","aw",@nobits
	.globl ep_pad_683
ep_pad_683:
	.space 252
	.section ".bss.rst!","aw",@nobits
	.globl ep_pad_684
ep_pad_684:
	.space 254
	.section ".bss.rxat_!","aw",@nobits
	.globl ep_pad_685
ep_pad_685:
	.space 252
	.section ".bss.s_dry!","aw",@nobits
	.globl ep_pad_686
ep_pad_686:
	.space 252
	.section ".bss.s_m2!","aw",@nobits
	.globl ep_pad_687
ep_pad_687:
	.space 252
	.section ".bss.s_mask!","aw",@nobits
	.globl ep_pad_688
ep_pad_688:
	.space 236
	.section ".bss.s_miss!","aw",@nobits
	.globl ep_pad_689
ep_pad_689:
	.space 252
	.section ".bss.saving!","aw",@nobits
	.globl ep_pad_690
ep_pad_690:
	.space 252
	.section ".bss.sdir.7!","aw",@nobits
	.globl ep_pad_691
ep_pad_691:
	.space 128
	.section ".bss.segs!","aw",@nobits
	.globl ep_pad_692
ep_pad_692:
	.space 246
	.section ".bss.send_parts!","aw",@nobits
	.globl ep_pad_693
ep_pad_693:
	.space 252
	.section ".bss.sent!","aw",@nobits
	.globl ep_pad_694
ep_pad_694:
	.space 248
	.section ".bss.settings_changed!","aw",@nobits
	.globl ep_pad_695
ep_pad_695:
	.space 252
	.section ".bss.sf!","aw",@nobits
	.globl ep_pad_696
ep_pad_696:
	.space 238
	.section ".bss.sf_geom!","aw",@nobits
	.globl ep_pad_697
ep_pad_697:
	.space 252
	.section ".bss.sf_made!","aw",@nobits
	.globl ep_pad_698
ep_pad_698:
	.space 252
	.section ".bss.sf_ok!","aw",@nobits
	.globl ep_pad_699
ep_pad_699:
	.space 252
	.section ".bss.sink_u!","aw",@nobits
	.globl ep_pad_700
ep_pad_700:
	.space 236
	.section ".bss.skip_now!","aw",@nobits
	.globl ep_pad_701
ep_pad_701:
	.space 252
	.section ".bss.skipped_!","aw",@nobits
	.globl ep_pad_702
ep_pad_702:
	.space 252
	.section ".bss.sl_tree!","aw",@nobits
	.globl ep_pad_703
ep_pad_703:
	.space 240
	.section ".bss.snd_ext_by200!","aw",@nobits
	.globl ep_pad_704
ep_pad_704:
	.space 252
	.section ".bss.snd_fdi_note!","aw",@nobits
	.globl ep_pad_705
ep_pad_705:
	.space 252
	.section ".bss.snd_raw!","aw",@nobits
	.globl ep_pad_706
ep_pad_706:
	.space 248
	.section ".bss.so!","aw",@nobits
	.globl ep_pad_707
ep_pad_707:
	.space 252
	.section ".bss.st!","aw",@nobits
	.globl ep_pad_708
ep_pad_708:
	.space 252
	.section ".bss.st_due!","aw",@nobits
	.globl ep_pad_709
ep_pad_709:
	.space 252
	.section ".bss.st_wait!","aw",@nobits
	.globl ep_pad_710
ep_pad_710:
	.space 204
	.section ".bss.std_pens!","aw",@nobits
	.globl ep_pad_711
ep_pad_711:
	.space 252
	.section ".bss.sub!","aw",@nobits
	.globl ep_pad_712
ep_pad_712:
	.space 124
	.section ".bss.syn_dsp!","aw",@nobits
	.globl ep_pad_713
ep_pad_713:
	.space 252
	.section ".bss.syn_win_made!","aw",@nobits
	.globl ep_pad_714
ep_pad_714:
	.space 212
	.section ".bss.sys_font!","aw",@nobits
	.globl ep_pad_715
ep_pad_715:
	.space 252
	.section ".bss.t_band.10!","aw",@nobits
	.globl ep_pad_716
ep_pad_716:
	.space 228
	.section ".bss.t_band.3!","aw",@nobits
	.globl ep_pad_717
ep_pad_717:
	.space 28
	.section ".bss.t_mask!","aw",@nobits
	.globl ep_pad_718
ep_pad_718:
	.space 236
	.section ".bss.tail.17!","aw",@nobits
	.globl ep_pad_719
ep_pad_719:
	.space 240
	.section ".bss.tc_fx!","aw",@nobits
	.globl ep_pad_720
ep_pad_720:
	.space 176
	.section ".bss.tdy!","aw",@nobits
	.globl ep_pad_721
ep_pad_721:
	.space 254
	.section ".bss.term_ran!","aw",@nobits
	.globl ep_pad_722
ep_pad_722:
	.space 254
	.section ".bss.tp_pen!","aw",@nobits
	.globl ep_pad_723
ep_pad_723:
	.space 230
	.section ".bss.tpl!","aw",@nobits
	.globl ep_pad_724
ep_pad_724:
	.space 254
	.section ".bss.tue_!","aw",@nobits
	.globl ep_pad_725
ep_pad_725:
	.space 252
	.section ".bss.use_t0!","aw",@nobits
	.globl ep_pad_726
ep_pad_726:
	.space 252
	.section ".bss.v_mask!","aw",@nobits
	.globl ep_pad_727
ep_pad_727:
	.space 236
	.section ".bss.w_ctl!","aw",@nobits
	.globl ep_pad_728
ep_pad_728:
	.space 248
	.section ".bss.was_idle!","aw",@nobits
	.globl ep_pad_729
ep_pad_729:
	.space 252
	.section ".bss.wc.2!","aw",@nobits
	.globl ep_pad_730
ep_pad_730:
	.space 252
	.section ".bss.web_pics_next!","aw",@nobits
	.globl ep_pad_731
ep_pad_731:
	.space 240
	.section ".bss.win_h!","aw",@nobits
	.globl ep_pad_732
ep_pad_732:
	.space 254
	.section ".bss.win_w!","aw",@nobits
	.globl ep_pad_733
ep_pad_733:
	.space 254
