@echo off
setlocal EnableDelayedExpansion

:: Audio
set BuildArkos=1
set BuildTrilo=1
set BuildWYZ=1
set BuildayFX=1
set BuildVGM=1
set BuildlVGM=1
set BuildlNDP=1
set BuildPCMEnc=1
set BuildPCMPlay=1
:: Image
set BuildBitmap=1
set BuildImage=1
set BuildCompress=1
set BuildTile=1
set BuildV9990=1
:: Misc
set BuildZip=1

:: Path
set Tools=..\..\..\tools
set MSXtk=%Tools%\MSXtk\bin
set AudioMisc=%Tools%\audio\misc
set Dest=..\content
set FullPath=%~d0%~p0

if not exist %Dest% md %Dest%

::=============================================================================
:: AUDIO
::=============================================================================

::-----------------------------------------------------------------------------
:: Build Arkos data
if %BuildArkos%==1 (
	echo ----------------------------------------
	echo Building Arkos data...
	if not exist %Dest%\arkos md %Dest%\arkos
	for %%I in (arkos\*.akg) do ( echo %%I & %MSXtk%\MSXbin.exe %%I -t g_AKG_%%~nI -ad -nodate -o %Dest%\arkos\akg_%%~nI.h )
	for %%I in (arkos\*.akm) do ( echo %%I & %MSXtk%\MSXbin.exe %%I -t g_AKM_%%~nI -ad -nodate -o %Dest%\arkos\akm_%%~nI.h )
	for %%I in (arkos\*.aky) do ( echo %%I & %MSXtk%\MSXbin.exe %%I -t g_AKY_%%~nI -ad -nodate -o %Dest%\arkos\aky_%%~nI.h )
	for %%I in (arkos\*.akl) do ( echo %%I & %MSXtk%\MSXbin.exe %%I -t g_AKL_%%~nI -ad -nodate -o %Dest%\arkos\akl_%%~nI.h )
	for %%I in (arkos\*.akx) do ( echo %%I & %MSXtk%\MSXbin.exe %%I -t g_AKX_%%~nI -ad -nodate -o %Dest%\arkos\akx_%%~nI.h )
	for %%I in (arkos\*.asm) do ( echo %%I & %Tools%\audio\misc\rxrepl.exe -f %%I -o %Dest%\arkos\akg_%%~nI.asm -s "db \"AT20\"" -r "db 65, 84, 50, 48 ; AT20" -s "db" -r ".db" -s "dw" -r ".dw" -s "^[A-Za-z0-9_]+" -r "\0:" )
)

::-----------------------------------------------------------------------------
:: Build Trilo data
if %BuildTrilo%==1 (
	echo ----------------------------------------
	echo Building Trilo music data...
	if not exist %Dest%\trilo md %Dest%\trilo
	if not exist %Dest%\trilo\out md %Dest%\trilo\out
	for %%I in (trilo\*.tmu) do (
		echo ---- Compiling TMU file %%~nI...
		%Tools%\audio\trilo\tmucompile.exe %%I %Dest%\trilo\out\tmu_%%~nI.asm
		%Tools%\audio\misc\rxrepl -f %Dest%\trilo\out\tmu_%%~nI.asm -o %Dest%\trilo\tmu_%%~nI.asm -s "\." -r "" -s "\$" -r "0x" -s "db" -r ".db" -s "0x.db" -r "0xdb" -s "dw" -r ".dw" -s "waveform_" -r "%%~nI_waveform_" -s "instrument_" -r "%%~nI_instrument_" -s "track_" -r "%%~nI_track_" -s "restart" -r "%%~nI_restart" -s "customvoice_" -r "%%~nI_customvoice_" -s "drummacro_" -r "%%~nI_drummacro_" 
		echo.
	)
	
	echo Building Trilo SFX data...
	%MSXtk%\MSXbin.exe trilo\SFX_TEST.afb -ad -nodate -o %Dest%\trilo\SFX_TEST.h
	copy trilo\SFX_TEST_WT.asm %Dest%\trilo\SFX_TEST_WT.asm
)

::-----------------------------------------------------------------------------
:: Build WYZ data
if %BuildWYZ%==1 (
	echo ----------------------------------------
	echo Building WYZ data...
	if not exist %Dest%\wyz md %Dest%\wyz
	for %%I in (wyz\*.mus) do call %AudioMisc%\wyz_merge.bat %%I %Dest%\wyz content\wyz
)

::-----------------------------------------------------------------------------
:: Build ayFX data
if %BuildayFX%==1 (
	echo ----------------------------------------
	echo Building ayFX data...
	if not exist %Dest%\ayfx md %Dest%\ayfx
	%MSXtk%\MSXbin.exe ayfx\ayfx_bank.afb  -ad -nodate -ascii -o %Dest%\ayfx\ayfx_bank.h
	%MSXtk%\MSXbin.exe ayfx\ayfx_fx017.afx -ad -nodate -ascii -o %Dest%\ayfx\ayfx_fx017.h
	%MSXtk%\MSXbin.exe ayfx\ayfx_fx019.afx -ad -nodate -ascii -o %Dest%\ayfx\ayfx_fx019.h
)

::-----------------------------------------------------------------------------
:: Build VGM data
if %BuildVGM%==1 (
	echo ----------------------------------------
	echo Building VGM data...
	if not exist %Dest%\vgm md %Dest%\vgm
	for %%I in (vgm\*.vgm) do (
		echo Converting %%I...
		%MSXtk%\MSXbin.exe %%I -t g_VGM_%%~nI -ad -nodate -o %Dest%\vgm\vgm_%%~nI.h
	)
)

::-----------------------------------------------------------------------------
:: Build lVGM data
if %BuildlVGM%==1 (
	echo ----------------------------------------
	echo Building lVGM data...
	if not exist %Dest%\lvgm md %Dest%\lvgm
	for %%I in (vgm\*.vgm) do (
		echo Converting %%I...
		%MSXtk%\MSXzip.exe %%I -t g_lVGM_%%~nI -ad -nodate -lVGM --split 16K --freq 60 -c   -o %Dest%\lvgm\lvgm_%%~nI.h
		%MSXtk%\MSXzip.exe %%I -t g_lVGM_%%~nI -ad -nodate -lVGM --split 16K --freq 60 -bin -o %Dest%\lvgm\lvgm_%%~nI.bin
	)

	copy /Y %Dest%\lvgm\lvgm_psg_ds4_03.bin           %Dest%\lvgm\ds4.lvm
	copy /Y %Dest%\lvgm\lvgm_psg_galious_05.bin       %Dest%\lvgm\galious.lvm
	copy /Y %Dest%\lvgm\lvgm_psg_goemon_07.bin        %Dest%\lvgm\goemon.lvm
	copy /Y %Dest%\lvgm\lvgm_psg_metalgear_05.bin     %Dest%\lvgm\mg.lvm
	copy /Y %Dest%\lvgm\lvgm_psg_honotori_09.bin      %Dest%\lvgm\honotori.lvm
	copy /Y %Dest%\lvgm\lvgm_psg_penguin_05.bin       %Dest%\lvgm\penguin.lvm
	copy /Y %Dest%\lvgm\lvgm_psg_yureikun_02.bin      %Dest%\lvgm\yureikun.lvm
	copy /Y %Dest%\lvgm\lvgm_psg2_timeless.bin        %Dest%\lvgm\timeless.lvm
	copy /Y %Dest%\lvgm\lvgm_mm_ff_03.bin             %Dest%\lvgm\ff.lvm
	copy /Y %Dest%\lvgm\lvgm_mm_laydock2_01.bin       %Dest%\lvgm\laydock2.lvm
	copy /Y %Dest%\lvgm\lvgm_mm_undeadline_03.bin     %Dest%\lvgm\undeadli.lvm
	copy /Y %Dest%\lvgm\lvgm_scc_f1spirit_01.bin      %Dest%\lvgm\f1spirit.lvm
	copy /Y %Dest%\lvgm\lvgm_scc_salamander_02.bin    %Dest%\lvgm\salamand.lvm
	copy /Y %Dest%\lvgm\lvgm_scc_manbow_03.bin        %Dest%\lvgm\manbow.lvm
	copy /Y %Dest%\lvgm\lvgm_scc_metagear2_10.bin     %Dest%\lvgm\mg2.lvm
	copy /Y %Dest%\lvgm\lvgm_ma_proyakyu_10.bin       %Dest%\lvgm\proyakyu.lvm
	copy /Y %Dest%\lvgm\lvgm_ma_xevious_01.bin        %Dest%\lvgm\xevious.lvm
	copy /Y %Dest%\lvgm\lvgm_opl2_beholder_02.bin     %Dest%\lvgm\beholder.lvm
	copy /Y %Dest%\lvgm\lvgm_opl2_dragonslayer_03.bin %Dest%\lvgm\dragonsl.lvm
	copy /Y %Dest%\lvgm\lvgm_opl3_moondriver_01.bin   %Dest%\lvgm\moondrv.lvm
	copy /Y %Dest%\lvgm\lvgm_opl3_sorcerian_06.bin    %Dest%\lvgm\sorceria.lvm
	copy /Y %Dest%\lvgm\lvgm_opl4_sonyc_07.bin        %Dest%\lvgm\sonyc.lvm
	copy /Y %Dest%\lvgm\lvgm_opn_konamic_08.bin       %Dest%\lvgm\konamic.lvm
	copy /Y %Dest%\lvgm\lvgm_opna_beholder3_02.bin    %Dest%\lvgm\eob3.lvm
	copy /Y %Dest%\lvgm\lvgm_opna_hydlide3_02.bin     %Dest%\lvgm\hydlide3.lvm
	copy /Y %Dest%\lvgm\lvgm_opna_valis2_23.bin       %Dest%\lvgm\valis2.lvm
	copy /Y %Dest%\lvgm\lvgm_opna_mistyblue_10.bin    %Dest%\lvgm\misty.lvm
)

::-----------------------------------------------------------------------------
:: Build NDP data
if %BuildlNDP%==1 (
	echo ----------------------------------------
	echo Building NDP data...
	if not exist %Dest%\ndp md %Dest%\ndp

	::---- Music
	for %%I in (ndp\*.ndp) do (
		echo Converting %%I...
		%MSXtk%\MSXbin.exe %%I -t g_NDP_%%~nI -skip 0 7 -ad -nodate -o %Dest%\ndp\%%~nI.h
	)

	::---- Sound FX
	for %%I in (ndp\*.nds) do (
		echo Converting %%I...
		%MSXtk%\MSXbin.exe %%I -t g_NDS_%%~nI -skip 0 7 -ad -nodate -o %Dest%\ndp\%%~nI.h
	)
)

::-----------------------------------------------------------------------------
:: Build pcmenc data
if %BuildPCMEnc%==1 (
	echo ----------------------------------------
	echo Building PCM-encoder data...
	if not exist %Dest%\pcm md %Dest%\pcm
	
	::---- 8 KHz
	for %%I in (pcm\*.wav) do (
		echo Converting %%I...
		%Tools%\audio\pcmenc\pcmenc.exe -dt1 31 -dt2 27 -dt3 388 %%I
	)
	move pcm\*.bin pcm\8K
	for %%I in (pcm\8K\*.bin) do %MSXtk%\MSXbin.exe %%I -t g_%%I_8K -ad -nodate -o %Dest%\pcm\pcm_8k_%%~nI.h
	
	::---- 11 KHz
	for %%I in (pcm\*.wav) do (
		echo Converting %%I...
		%Tools%\audio\pcmenc\pcmenc.exe -dt1 32 -dt2 27 -dt3 265 %%I
	)
	move pcm\*.bin pcm\11K
	for %%I in (pcm\11K\*.bin) do %MSXtk%\MSXbin.exe %%I -t g_%%I_11K -ad -nodate -o %Dest%\pcm\pcm_11k_%%~nI.h
	
	::---- 22 KHz
	for %%I in (pcm\*.wav) do (
		echo Converting %%I...
		%Tools%\audio\pcmenc\pcmenc.exe -rto 2 -dt1 156 -dt2 27 -dt3 141 %%I
	)
	move pcm\*.bin pcm\22K
	for %%I in (pcm\22K\*.bin) do %MSXtk%\MSXbin.exe %%I -t g_%%I_22K -ad -nodate -o %Dest%\pcm\pcm_22k_%%~nI.h
	
	::---- 44 KHz
	for %%I in (pcm\*.wav) do (
		echo Converting %%I...
		%Tools%\audio\pcmenc\pcmenc.exe -p 1 -rto 3 -dt1 73 -dt2 84 -dt3 87 %%I
	)
	move pcm\*.bin pcm\44K
	for %%I in (pcm\44K\*.bin) do %MSXtk%\MSXbin.exe %%I -t g_%%I_44K -ad -nodate -o %Dest%\pcm\pcm_44k_%%~nI.h
)

::-----------------------------------------------------------------------------
:: Build pcmplay data
if %BuildPCMPlay%==1 (
	echo ----------------------------------------
	echo Building PCMPlayer data...
	for %%I in (pcm\pcmplay\*.pcm) do %MSXtk%\MSXbin.exe %%I -nodate -o %Dest%\pcm\pp_%%~nI.h
)

::=============================================================================
:: IMAGE
::=============================================================================

::-----------------------------------------------------------------------------
:: Build bitmap data
if %BuildBitmap%==1 (
	echo ----------------------------------------
	echo Building bitmap data...
	%MSXtk%\MSXimg.exe img\image01.png -pos 0 0 -size 256 192 -bpc 4 --bload -format c -nodate -out %Dest%\img\data_sc5_msx1.h  -pal msx1
	%MSXtk%\MSXimg.exe img\image01.png -pos 0 0 -size 256 192 -bpc 4 --bload -format c -nodate -out %Dest%\img\data_sc5_cust.h  -pal custom
	%MSXtk%\MSXimg.exe img\image01.png -pos 0 0 -size 256 192 -bpc 4 --bload -format c -nodate -out %Dest%\img\data_sc5_pal24.h -pal custom --pal24
	%MSXtk%\MSXimg.exe img\image01.png -pos 0 0 -size 256 192 -bpc 4 --bload -format c -nodate -out %Dest%\img\data_sc5_input.h -pal input 8 0x000000 0x222222 0x444444 0x666666 0x888888 0xAAAAAA 0xCCCCCC 0xEEEEEE
	%MSXtk%\MSXimg.exe img\image01.png -pos 0 0 -size 256 192 -bpc 8 --bload -format c -nodate -out %Dest%\img\data_sc8.h

	%MSXtk%\MSXimg.exe img\image01.png -pos 0 0 -size 256 192 -bpc 4 --bload -format bin -nodate -out %Dest%\img\data_msx1.sc5  -pal msx1
	%MSXtk%\MSXimg.exe img\image01.png -pos 0 0 -size 256 192 -bpc 4 --bload -format bin -nodate -out %Dest%\img\data_cust.sc5  -pal custom
	%MSXtk%\MSXimg.exe img\image01.png -pos 0 0 -size 256 192 -bpc 4 --bload -format bin -nodate -out %Dest%\img\data_pal24.sc5 -pal custom --pal24
	%MSXtk%\MSXimg.exe img\image01.png -pos 0 0 -size 256 192 -bpc 8 --bload -format bin -nodate -out %Dest%\img\data.sc8

	%MSXtk%\MSXimg.exe img\image01.png -pos 0 0 -size 256 192 -bpc 16 -format c -nodate -out %Dest%\img\data_bd16.h

	%MSXtk%\MSXimg.exe img\image00.png -pos 0 0 -size 128 128 -bpc 4  -format bin -nodate -out %Dest%\img\data00_sc5.bin -pal msx1
	%MSXtk%\MSXimg.exe img\image00.png -pos 0 0 -size 128 128 -bpc 8  -format bin -nodate -out %Dest%\img\data00_sc8.bin
	%MSXtk%\MSXimg.exe img\image00.png -pos 0 0 -size 128 128 -bpc 16 -format bin -nodate -out %Dest%\img\data00_db16.bin

	%MSXtk%\MSXimg.exe img\image10.png -pos 0 0 -size 128 128 -bpc 4  -format bin -nodate -out %Dest%\img\data10_sc5.bin -pal msx1
	%MSXtk%\MSXimg.exe img\image10.png -pos 0 0 -size 128 128 -bpc 8  -format bin -nodate -out %Dest%\img\data10_sc8.bin
	%MSXtk%\MSXimg.exe img\image10.png -pos 0 0 -size 128 128 -bpc 16 -format bin -nodate -out %Dest%\img\data10_db16.bin

	%MSXtk%\MSXimg.exe img\image01.png -nodate -out %Dest%\img\image01_p1.bin   -mode p1  
	%MSXtk%\MSXimg.exe img\image01.png -nodate -out %Dest%\img\image01_p2.bin   -mode p2  
	%MSXtk%\MSXimg.exe img\image01.png -nodate -out %Dest%\img\image01_p4.bin   -mode p4  
	%MSXtk%\MSXimg.exe img\image01.png -nodate -out %Dest%\img\image01_p6.bin   -mode p6  
	%MSXtk%\MSXimg.exe img\image01.png -nodate -out %Dest%\img\image01_b8.bin   -mode b8  
	%MSXtk%\MSXimg.exe img\image01.png -nodate -out %Dest%\img\image01_b16.bin  -mode b16  
	%MSXtk%\MSXimg.exe img\image01.png -nodate -out %Dest%\img\image01_yjk.bin  -mode yjk
	%MSXtk%\MSXimg.exe img\image01.png -nodate -out %Dest%\img\image01_yjkp.bin -mode yjkp
	%MSXtk%\MSXimg.exe img\image01.png -nodate -out %Dest%\img\image01_yuv.bin  -mode yuv
	%MSXtk%\MSXimg.exe img\image01.png -nodate -out %Dest%\img\image01_yuvp.bin -mode yuvp
)

::-----------------------------------------------------------------------------
:: Build image data
if %BuildImage%==1 (
	echo ----------------------------------------
	echo Building image data...
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\data_bmp_8b.h     -pos 16 16  -size 16 16 -num 6 1  -name g_DataBmp8b    -trans 0xFF00FF -bpc 8
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\data_bmp_4b.h     -pos 16 16  -size 16 16 -num 6 1  -name g_DataBmp4b    -trans 0xFF00FF -bpc 4 -pal msx1
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\data_bmp_2b.h     -pos 16 16  -size 16 16 -num 6 1  -name g_DataBmp2b    -trans 0xFF00FF -bpc 2 -pal custom
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\data_sprt_8.h     -pos 0 144  -size 8 8   -num 32 3 -name g_DataSprt8    -trans 0xFF00FF -bpc 1
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\data_sprt_16.h    -pos 0 80   -size 8 8   -num 12 4 -name g_DataSprt16   -trans 0xFF00FF -bpc 1
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\data_sprt_16or.h  -pos 128 80 -size 8 8   -num 12 4 -name g_DataSprt16or -trans 0xFF00FF -bpc 1
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\data_sprt_16il.h  -pos 0 160  -size 8 8   -num 12 8 -name g_DataSprt16il -trans 0xFF00FF -bpc 1
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\data_sprt_layer.h -pos 0 128  -size 16 16 -num 13 1 -name g_DataSprtLayer -mode sprt ^
		-l i16 0 0 1 1 0x311433 ^
		-l i16 0 0 1 1 0xFDF3F1 0xBAD6D2 0x7A9CAB ^
		-l i16 0 0 1 1 0xEB8929 0xC0524B ^
		-l i16 0 0 1 1 0x311433 0xBAD6D2 0x7A9CAB 0xC0524B
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\data_sprt_ball.h -pos 192 160 -size 16 16 -num 3 1 -name g_DataSprtBall -mode sprt ^
		-l i16 0 0 1 1 0xCCC35E 0xDED087 ^
		-l i16 0 0 1 1 0xCCC35E
	%MSXtk%\MSXimg.exe img\data.png -nodate -out %Dest%\data_bg.h -pos 128 160 -size 8 8 -num 8 3 -name g_DataBackground -mode sprt -l i8 0 0 1 1 0xFFFDFF

	%MSXtk%\MSXimg.exe img\data_bg.png -out %Dest%\data_bg_gm2i.h -mode gm2i -pos 0 96 -size 256 40
)

::-----------------------------------------------------------------------------
:: Build compressed image data
if %BuildCompress%==1 (
	echo ----------------------------------------
	echo Building compress data...
	if not exist %Dest%\8b md %Dest%\8b
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\8b\data_bmp_8b_no.h    -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp8b_no    -trans 0xFF00FF -bpc 8
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\8b\data_bmp_8b_c16.h   -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp8b_c16   -trans 0xFF00FF -bpc 8 -compress crop16
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\8b\data_bmp_8b_cl16.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp8b_cl16  -trans 0xFF00FF -bpc 8 -compress cropline16
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\8b\data_bmp_8b_c32.h   -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp8b_c32   -trans 0xFF00FF -bpc 8 -compress crop32
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\8b\data_bmp_8b_cl32.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp8b_cl32  -trans 0xFF00FF -bpc 8 -compress cropline32
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\8b\data_bmp_8b_c256.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp8b_c256  -trans 0xFF00FF -bpc 8 -compress crop256
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\8b\data_bmp_8b_cl256.h -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp8b_cl256 -trans 0xFF00FF -bpc 8 -compress cropline256
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\8b\data_bmp_8b_rle0.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp8b_rle0  -trans 0xFF00FF -bpc 8 -compress rle0
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\8b\data_bmp_8b_rle4.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp8b_rle4  -trans 0xFF00FF -bpc 8 -compress rle4
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\8b\data_bmp_8b_rle8.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp8b_rle8  -trans 0xFF00FF -bpc 8 -compress rle8
	if not exist %Dest%\4b md %Dest%\4b
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\4b\data_bmp_4b_no.h    -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp4b_no    -trans 0xFF00FF -bpc 4
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\4b\data_bmp_4b_c16.h   -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp4b_c16   -trans 0xFF00FF -bpc 4 -compress crop16
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\4b\data_bmp_4b_cl16.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp4b_cl16  -trans 0xFF00FF -bpc 4 -compress cropline16
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\4b\data_bmp_4b_c32.h   -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp4b_c32   -trans 0xFF00FF -bpc 4 -compress crop32
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\4b\data_bmp_4b_cl32.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp4b_cl32  -trans 0xFF00FF -bpc 4 -compress cropline32
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\4b\data_bmp_4b_c256.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp4b_c256  -trans 0xFF00FF -bpc 4 -compress crop256
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\4b\data_bmp_4b_cl256.h -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp4b_cl256 -trans 0xFF00FF -bpc 4 -compress cropline256
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\4b\data_bmp_4b_rle0.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp4b_rle0  -trans 0xFF00FF -bpc 4 -compress rle0
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\4b\data_bmp_4b_rle4.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp4b_rle4  -trans 0xFF00FF -bpc 4 -compress rle4
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\4b\data_bmp_4b_rle8.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp4b_rle8  -trans 0xFF00FF -bpc 4 -compress rle8
	if not exist %Dest%\2b md %Dest%\2b
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\2b\data_bmp_2b_no.h    -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp2b_no    -trans 0xFF00FF -bpc 2
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\2b\data_bmp_2b_c16.h   -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp2b_c16   -trans 0xFF00FF -bpc 2 -compress crop16
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\2b\data_bmp_2b_cl16.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp2b_cl16  -trans 0xFF00FF -bpc 2 -compress cropline16
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\2b\data_bmp_2b_c32.h   -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp2b_c32   -trans 0xFF00FF -bpc 2 -compress crop32
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\2b\data_bmp_2b_cl32.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp2b_cl32  -trans 0xFF00FF -bpc 2 -compress cropline32
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\2b\data_bmp_2b_c256.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp2b_c256  -trans 0xFF00FF -bpc 2 -compress crop256
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\2b\data_bmp_2b_cl256.h -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp2b_cl256 -trans 0xFF00FF -bpc 2 -compress cropline256
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\2b\data_bmp_2b_rle0.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp2b_rle0  -trans 0xFF00FF -bpc 2 -compress rle0
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\2b\data_bmp_2b_rle4.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp2b_rle4  -trans 0xFF00FF -bpc 2 -compress rle4
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\2b\data_bmp_2b_rle8.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp2b_rle8  -trans 0xFF00FF -bpc 2 -compress rle8
	if not exist %Dest%\1b md %Dest%\1b
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\1b\data_bmp_1b_no.h    -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp1b_no    -trans 0xFF00FF -bpc 1
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\1b\data_bmp_1b_c16.h   -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp1b_c16   -trans 0xFF00FF -bpc 1 -compress crop16
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\1b\data_bmp_1b_cl16.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp1b_cl16  -trans 0xFF00FF -bpc 1 -compress cropline16
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\1b\data_bmp_1b_c32.h   -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp1b_c32   -trans 0xFF00FF -bpc 1 -compress crop32
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\1b\data_bmp_1b_cl32.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp1b_cl32  -trans 0xFF00FF -bpc 1 -compress cropline32
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\1b\data_bmp_1b_c256.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp1b_c256  -trans 0xFF00FF -bpc 1 -compress crop256
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\1b\data_bmp_1b_cl256.h -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp1b_cl256 -trans 0xFF00FF -bpc 1 -compress cropline256
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\1b\data_bmp_1b_rle0.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp1b_rle0  -trans 0xFF00FF -bpc 1 -compress rle0
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\1b\data_bmp_1b_rle4.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp1b_rle4  -trans 0xFF00FF -bpc 1 -compress rle4
	%MSXtk%\MSXimg.exe img\data.png -copy gk.txt -nodate -out %Dest%\1b\data_bmp_1b_rle8.h  -pos 16 0 -size 16 16 -num 1 1 -name g_DataBmp1b_rle8  -trans 0xFF00FF -bpc 1 -compress rle8
)

::-----------------------------------------------------------------------------
:: Build tiles data
if %BuildTile%==1 (
	echo ----------------------------------------
	echo Building tiles data...
	if not exist %Dest%\tile md %Dest%\tile
	%MSXtk%\MSXimg.exe img\city.png -nodate -out %Dest%\tile\data_tile_gm2.h -mode gm2 -name g_DataTileGM2 -pos 0 256 -size 192  144 -offset 0
	%MSXtk%\MSXimg.exe img\city.png -nodate -out %Dest%\tile\data_map_gm2.h  -mode gm2 -name g_DataMapGM2  -pos 0 320 -size 1024 192 -offset 0
	REM %MSXtk%\MSXimg.exe img\city.png -nodate -out %Dest%\tile\data_tile_gm1.h -mode gm1 -name g_DataTileGM1 -pos 0 160 -size 192 144 -offset 0
	%MSXtk%\MSXimg.exe misc\naruto2413_qrcode.png -nodate -mode gm2 -name g_QRCode -pos 0 0 -size 64 64 -out %Dest%\img\naruto2413_qrcode.h
)

::-----------------------------------------------------------------------------
:: Build V9990 data
if %BuildV9990%==1 (
	echo ----------------------------------------
	echo Building V9990 data...
	if not exist %Dest%\v9990 md %Dest%\v9990
	echo -- Tiles
	%MSXtk%\MSXimg.exe img\data.png    -copy gk.txt -nodate -out %Dest%\v9990\data_v9_chr.h  -pos 0 128 -size 256 16 -name g_DataV9Chr  -trans 0xFF00FF -bpc 4 -pal custom --pal24
	%MSXtk%\MSXimg.exe img\data_bg.png -copy gk.txt -nodate -out %Dest%\v9990\data_v9_bg.h   -pos 0 0   -size 256 48 -name g_DataV9BG   -trans 0xFF00FF -bpc 4 -pal custom --pal24
	%MSXtk%\MSXimg.exe img\font16.png  -copy gk.txt -nodate -out %Dest%\v9990\data_v9_font.h -pos 0 8   -size 256 24 -name g_DataV9Font -trans 0xFF00FF -bpc 4 -pal custom --pal24
	echo -- Bitmap
	%MSXtk%\MSXimg.exe img\data_bg.png -nodate -out   %Dest%\v9990\data_bg_bp2.bin -size 256 64 -mode bmp -color p2    -trans 0xFF00FF -pal custom --paloff 0 --palcrop --pal24
	%MSXtk%\MSXimg.exe img\data_bg.png -nodate -out   %Dest%\v9990\data_bg_bp4.bin -size 256 64 -mode bmp -color p4    -trans 0xFF00FF -pal custom --paloff 0 --palcrop --pal24
	%MSXtk%\MSXimg.exe img\data_bg.png -nodate -out   %Dest%\v9990\data_bg_bp6.bin -size 256 64 -mode bmp -color p6    -trans 0xFF00FF -pal custom --paloff 0 --palcrop --pal24
	%MSXtk%\MSXimg.exe img\data_bg.png -nodate -out   %Dest%\v9990\data_bg_bd8.bin -size 256 64 -mode bmp -color rgb8  -trans 0xFF00FF
	%MSXtk%\MSXimg.exe img\data_bg.png -nodate -out  %Dest%\v9990\data_bg_bd16.bin -size 256 64 -mode bmp -color rgb16 -trans 0xFF00FF
	%MSXtk%\MSXimg.exe img\data_bg.png -nodate -out  %Dest%\v9990\data_bg_byjk.bin -size 256 64 -mode bmp -color yjk   -trans 0xFF00FF
	%MSXtk%\MSXimg.exe img\data_bg.png -nodate -out %Dest%\v9990\data_bg_byjkp.bin -size 256 64 -mode bmp -color yjkp  -trans 0xFF00FF -pal custom --paloff 0 --palcrop --pal24
	%MSXtk%\MSXimg.exe img\data_bg.png -nodate -out  %Dest%\v9990\data_bg_byuv.bin -size 256 64 -mode bmp -color yuv   -trans 0xFF00FF
	%MSXtk%\MSXimg.exe img\data_bg.png -nodate -out %Dest%\v9990\data_bg_byuvp.bin -size 256 64 -mode bmp -color yuvp  -trans 0xFF00FF -pal custom --paloff 0 --palcrop --pal24
)




::=============================================================================
:: MISC
::=============================================================================

::-----------------------------------------------------------------------------
:: Generate Zip data
if %BuildZip%==1 (
	echo ----------------------------------------
	echo Building Zip data...
	if not exist %Dest%\zip md %Dest%\zip

	echo ---- No compression ----
	%MSXtk%\MSXimg.exe img\image10.png -nodate -pos 0 0 -size 128 128 -bpc 4 -format bin -out %Dest%\zip\data10.bin -pal msx1
	%MSXtk%\MSXimg.exe img\image01.png -nodate -pos 0 0 -size 256 100 -bpc 4 -format bin -out %Dest%\zip\data01.bin

	echo ---- RLEp compression ----
	%MSXtk%\MSXzip.exe %Dest%\zip\data10.bin -nodate -bin -rlep -def auto -incdef -o %Dest%\zip\data10.rlep
	%MSXtk%\MSXzip.exe %Dest%\zip\data01.bin -nodate -bin -rlep -def auto -incdef -o %Dest%\zip\data01.rlep

	echo ---- RLE0/4/8 compression ----
	%MSXtk%\MSXzip.exe %Dest%\zip\data10.bin -nodate -bin -rle0 -def auto -incdef -o %Dest%\zip\data10.rl0
	%MSXtk%\MSXzip.exe %Dest%\zip\data01.bin -nodate -bin -rle0 -def auto -incdef -o %Dest%\zip\data01.rl0
	%MSXtk%\MSXzip.exe %Dest%\zip\data10.bin -nodate -bin -rle4 -def auto -incdef -o %Dest%\zip\data10.rl4
	%MSXtk%\MSXzip.exe %Dest%\zip\data01.bin -nodate -bin -rle4 -def auto -incdef -o %Dest%\zip\data01.rl4
	%MSXtk%\MSXzip.exe %Dest%\zip\data10.bin -nodate -bin -rle8 -def auto -incdef -o %Dest%\zip\data10.rl8
	%MSXtk%\MSXzip.exe %Dest%\zip\data01.bin -nodate -bin -rle8 -def auto -incdef -o %Dest%\zip\data01.rl8

	echo ---- ZX0 compression ----
	%Tools%\compress\ZX0\zx0.exe -f %Dest%\zip\data10.bin %Dest%\zip\data10.zx0
	%Tools%\compress\ZX0\zx0.exe -f %Dest%\zip\data01.bin %Dest%\zip\data01.zx0

	echo ---- LZ48 compression ----
	%Tools%\compress\LZ48\lz48.exe -i %Dest%\zip\data10.bin -o %Dest%\zip\data10.z48
	%Tools%\compress\LZ48\lz48.exe -i %Dest%\zip\data01.bin -o %Dest%\zip\data01.z48
	%MSXtk%\MSXbin.exe %Dest%\zip\data01.z48 -nodate -t g_Data01 -ad -o %Dest%\zip\data01_z48.h

	echo ---- Bitbuster compression ----
	copy %Dest%\zip\data10.bin %Tools%\compress\Bitbuster\data10.tmp
	copy %Dest%\zip\data01.bin %Tools%\compress\Bitbuster\data01.tmp
	set PrevCD=!cd!
	cd %Tools%\compress\Bitbuster
	pack.exe data10.tmp
	pack.exe data01.tmp
	cd !PrevCD!
	copy %Tools%\compress\Bitbuster\data10.tmp.pck %Dest%\zip\data10.pck
	copy %Tools%\compress\Bitbuster\data01.tmp.pck %Dest%\zip\data01.pck
	del /Q %Tools%\compress\Bitbuster\*.tmp

	echo ---- Bitbuster 2 compression ----
	%Tools%\compress\Bitbuster\BitBuster2.exe %Dest%\zip\data10.bin -o %Dest%\zip\data10.bb2
	%Tools%\compress\Bitbuster\BitBuster2.exe %Dest%\zip\data01.bin -o %Dest%\zip\data01.bb2

	echo ---- Pletter compression ----
	%Tools%\compress\Pletter\pletter.exe %Dest%\zip\data10.bin %Dest%\zip\data10.pl5
	%Tools%\compress\Pletter\pletter.exe %Dest%\zip\data01.bin %Dest%\zip\data01.pl5
	%MSXtk%\MSXbin.exe %Dest%\zip\data01.pl5 -nodate -t g_Data01 -ad -o %Dest%\zip\data01_pl5.h
)

pause