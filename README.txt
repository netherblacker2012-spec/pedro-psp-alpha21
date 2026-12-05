MY FRIEND PEDRO (2014 Flash) -> PSP    |  ALPHA 1.21  (man 1)
==========================================================

MENU
  D-pad len/xuong chon, Cross hoac Start de vao. Co muc START GAME, CONTROLS, QUIT.
  Trong game: Start = ve menu, Select = pause (hoac choi lai khi chet/thang man).

DIEU KHIEN (moi ngon tay giu mot nhom nut, choi duoc cung luc)
  Analog trai/phai : chay
  Analog len       : nhay (giu de nhay cao)
  Analog xuong     : cui; vua chay vua bam xuong = LAN
  Nut mat          : NGAM 8 huong: Triangle = len, Cross = xuong,
                     Square = trai, Circle = phai (bam 2 nut de ngam cheo).
                     Tay cam sung xoay theo huong ngam.
                     Khong bam nut nao: ngam theo huong dang chay.
  R                : ban
  L                : slow-motion (giu; ton nang luong, giet dich de hoi).
                     Dang o tren khong + L + analog trai/phai = lon nguoi.
  NHAY TUONG       : o tren khong, ap sat tuong (nhan vat tu nghieng chan vao tuong),
                     NHA nut nhay roi bam lai de da ra khoi tuong.
  D-pad phai/trai  : doi vu khi tien/lui  [alpha: co san ca 7 vu khi]
  D-pad xuong      : nap dan

MUC TIEU
  Bat dau tren mai nha. Ban vo cua so mai (skylight) de roi xuong quan an,
  giet het 11 ten gangster roi di den cuoi hem ben phai.

BUILD (Windows + WSL, da cai pspdev)
  psp-pacman -S sdl2 sdl2_image sdl2_mixer     # chi can lan dau
  cd pedro-psp
  make dist
  -> copy NOI DUNG thu muc dist/ (EBOOT.PBP + thu muc assets) vao PSP/GAME/Pedro/
  -> hoac mo dist/EBOOT.PBP bang PPSSPP de choi thu

NEU make BAO LOI
  Copy nguyen van loi gui lai. Cho de hong nhat la dong LIBS trong Makefile
  (ten thu vien SDL2 tren pspdev co the khac mot chut).

DA LAM (alpha 1)
  - Nen man 1 va mat na va cham dung theo hinh vector goc (ghep tu SWF)
  - Nhan vat, 7 vu khi, gangster, am thanh va nhac that tu game
  - Vat ly dung thong so goc (chay 6, nhay 5, trong luc 0.4, slow-mo 0.3)
  - Animation that cua gangster tu SWF: dung tho, di bo, ngam ban, nga ra sau/nga up khi chet
  - Lua dau nong sung (muzzle flash) cho nguoi choi va dich
  - Dich AI don gian: tien lai, ban co do lech; headshot x3; mau dich 20

CHUA CO
  - Cac man 2-11 va boss, vat pham nhat duoc (dan/medipack)
  - Thang may, animation chet cua nguoi choi, ke dich co tay xoay
  - Cua so mai goc co hieu ung vo, mau, shell dan
  - Test tren may that: ban nay moi chay thu logic tren may tinh

LUU Y: tai nguyen game thuoc DeadToast Entertainment. Chi dung ca nhan,
dung phat tan ban port.

ANH XMB
  ICON0.PNG (144x80) = thumb game tren XMB (logo My Friend Pedro)
  PIC1.PNG (480x272) = anh nen khi chon game (sung + chuoi)
  Duoc gan san trong Makefile, EBOOT.PBP se tu dong nhung 2 anh nay.

BAN 1.2 (GOM CAC THAY DOI CUA 1.13)
  - Viet lai vat ly nguoi choi theo mo hinh goc (than nguoi xoay, lan, nhay tuong, lon nguoi)
  - Buoc thoi gian theo dt thuc (khong con buoc co dinh 32Hz) + vsync + camera mem hon
  - Tay xoay theo huong ngam (tach than, dau, 2 tay tu SWF)
  - Animation chan that: chay, chay lui, tren khong, lan, cui
  - Menu co anh sung va chuoi
  - Bat PSP_LARGE_MEMORY (PSP-2000+). Neu PPSSPP bao loi thi xoa dong do trong Makefile.

SUA LOI CAU THANG (alpha 1.21)
  - Nen va ban do va cham truoc day bi cat o do cao y=300, trong khi cau thang thoat hiem keo len rat cao.
    Nay dung lai day du chieu cao (2 hang tile 512x512).
  - Ban do va cham gom ca vung da giac co mau trong suot (giong hitTest cua Flash), nen cac san cau thang
    thoat hiem (tang thap nhat) da co va cham.
  - Du lieu goc chi co 1 san mong o duoi va 1 khoi chu nhat o giua, nen khong leo duoc cau thang.
    src/stairs.h them hitbox rieng: 3 san + 2 doc cau thang (co o hong cho cau thang xuyen qua san).
    Co the sua toa do trong file do neu thay lech.
