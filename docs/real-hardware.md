# 在 VirtualBox 或真的電腦上開機

**中文** | [English](en/real-hardware.md)

> **一句話版：** 網頁只是外框。網頁裡跑的那片「光碟」`MYDOS.ISO`，放進任何一台 x86-64 電腦（虛擬的或真的）都能開機。

## 為什麼說 MYDOS 是真的作業系統

網頁版裡有一台用 QEMU 模擬出來的 PC：CPU、記憶體、IDE 硬碟、BIOS 都有。開機時你會先看到 `SeaBIOS` 和 `Booting from DVD/CD...`，這是虛擬主機板的 BIOS。接著 Limine 載入 MYDOS 核心，把 CPU 切到 64 位元模式。從這一刻起，中斷、記憶體分頁、ring 3 保護、FAT16 硬碟都是 MYDOS 自己管的，它完全不知道自己在網頁裡。

證明方法很簡單：換一台「電腦」開機。

## 方法 1：VirtualBox（最簡單）

1. 從網站的 Start 選單下載 `MYDOS.ISO`。想要 C 槽的話，也下載 https://codinguniversefromeric.github.io/mydos-online/disk.img.gz ，用 7-Zip 解壓縮成 `disk.img`。
2. （要 C 槽才需要）把磁碟轉成 VirtualBox 的格式：
   ```text
   VBoxManage convertfromraw disk.img mydos-c.vdi --format VDI
   ```
3. 新增虛擬機：類型選 **Other**、版本選 **Other/Unknown (64-bit)**，記憶體 256 MB，先不要建硬碟。
4. 設定 → 存放裝置：在 **IDE 控制器**上掛 `MYDOS.ISO`（光碟）；要 C 槽的話，再把 `mydos-c.vdi` 掛在同一個 IDE 控制器當主碟。
5. 設定 → 系統：EFI 可開可不開，Limine 兩種都支援。
6. 開機。

如果沒有掛硬碟，開機會出現 `[FAIL] No hard disk`，但命令列照樣可以用。這正好說明 MYDOS 是真的在偵測硬體。

## 方法 2：本機的 QEMU

照著里程碑 1 裝好 WSL 和工具後，在專案資料夾打 `make run`。網頁版用的就是這個指令做出來的同一個 ISO。

## 方法 3：真的電腦（進階，有限制）

`MYDOS.ISO` 是「混合式」映像，可以直接寫進 USB 隨身碟：Windows 用 Rufus 並選 **DD 模式**，Linux 用 `dd`。寫入會清掉隨身碟上的所有資料。

開機前要知道 MYDOS 的驅動程式還很陽春：

| 硬體 | MYDOS 目前支援 | 在新電腦上會怎樣 |
| --- | --- | --- |
| 開機 | Legacy BIOS 和 UEFI 都可以 | 要關掉 Secure Boot |
| 鍵盤 | PS/2 | USB 鍵盤要 BIOS 開啟「USB Legacy Support」才會被模擬成 PS/2；有些筆電沒有這個選項 |
| 硬碟 | 傳統 IDE（port 0x1F0） | 現代電腦用 AHCI／NVMe，MYDOS 找不到硬碟，會顯示 `[FAIL]`，沒有 C 槽 |
| 螢幕 | Limine 給的 framebuffer | 大多可以 |

所以在新電腦上，你多半會看到 MYDOS 開機成功、可以打指令，但沒有 C 槽。比較舊、BIOS 可以把 SATA 設成「IDE 相容模式」的電腦最有機會什麼都正常。這也是作業系統開發最難的地方：寫核心不是最難的，支援真實世界五花八門的硬體才是。

## 練習題

- [ ] 在 VirtualBox 裡打 `MEM`，把虛擬機記憶體改成 512 MB 再開機，看數字有沒有跟著變
- [ ] 把 VirtualBox 的硬碟改掛到 SATA (AHCI) 控制器，看看 MYDOS 會怎麼回報
- [ ] 進階：替 MYDOS 寫 AHCI 驅動，讓新電腦也有 C 槽
