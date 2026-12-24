import json
s={}
def a(c,ev,*ids):
    for i in ids.__iter__(): s[i]=[c,ev]
L='release/reports/logs'
a('ok','Package run, screenshots h/g series, `50_gate_a/b`','E07','E08','E11','E12','P01','P11','P18','X01','U05','D01','D05','G22')
a('ok','Package run `14_library` 15/0','E05','E06')
a('ok','Package run `11_touch` 25/0: the test ROM itself shows the expected coordinates','E03','D03','D04','D08','D11')
a('ok','Package run `10_layouts` 22/0','D06','D09','D12')
a('ok','Package run `70_ui_pip` 10/0','D07')
a('ok','Package run `12_pad` 27/0, simulated controller','E14','D13','D14','D15','D16','D17')
a('ok','Package run `13_keys_persist_a/b` 18/0, relaunched','E13','E15','E16')
a('ok','Package run `15_save_a/b` 10/0 with a test cartridge, two launches; not with Wild World, which refuses to save in its intro','E04')
a('ok','Package loads a stock melonDS 1.1 state and stock loads ours (300 frames)','E10')
a('part','Import is byte exact; a real melonDS game save was not available','E09')
a('ok','300 stepped frames in the package with interpolation on/off/toggled: identical state files','G06')
a('ok','SHA-256 of ROM and melonDS tree equal before and after','P19')
a('ok','Icon in exe, library and title bar in package shots','U13')
a('part','Speed 1.000 in the package over 40 s; 60 s run not done','E01')
a('part','0 underruns over 60 s in the core test only; nobody has listened','E02')
a('unv','Skipped in test mode','E17')
a('part','Wide sides show real geometry; large objects still pop in near the edges','D02')
dev='Matched on/off/back in the app on builds before the last link; not repeated on the final package'
a('unv',dev,'G01','G05','G07','G08','G09','G10','G11','G12','G13','G14','G16','G17','G18','G19','G20','P13','P06','P14')
a('unv','Module tests pass; not observed in the final package','G02','G03','G04','P02','P03','P05','P07','P17','U10','U11','D10','D19')
a('part','50 of 53 settings return exactly; disp_aspect and disp_layout differ slightly, hi-res icons had no effect','G21')
a('ok','Town map text in the app and dialogue in package shots','G15','P09')
a('part','Trees good in town; snowy trees are too dark','P16','P08')
a('ok','Stars in main view in package town shots','P12')
a('unv','Pack has 336 icons; inventory page never reached in the app','P15')
a('ok','Pack built from the ROM in the package; ROM hash unchanged','P10')
a('ok','Package shot h04-h07','P04')
a('unv','80 screenshots in the app before the last link','U01','U02','U03','U04','U06','U07','U08','U09','D18','U12')
a('unv','Folder complete; rebuild on a clean PC not tried','X02')
a('part','One short quiet reading: 151 fps shown at 1080p in town, 5.9 ms GPU, 4.8 ms CPU; 27-96 while busy; no long run','X03')
a('unv','See replay run','R01','R02','R03','R04','R05','R06','R07','R08','R09')
a('part','Original pixels shown, but stretched to 16:9 unless the aspect is set to 4:3 (h05_standard.png)','G22')
a('unv','Values load from the profile; effect not compared on its own','P04')
import sys,os
rep=json.load(open(sys.argv[1])) if len(sys.argv)>1 else {}
s.update(rep); json.dump(s,open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'status.json'),'w',encoding='utf8'),indent=0,ensure_ascii=False)
