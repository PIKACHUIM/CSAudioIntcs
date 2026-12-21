<div align="center">

# حزمة تعريفات Windows لأجهزة ChromeBook/Box

مجموعة حزم تعريفات لأجهزة Chromebook/box، تضم عشرات التعريفات لأجهزة Chrome غير الشائعة

![platform](docs/badges/platform.svg) ![drivers](docs/badges/drivers.svg) ![installer](docs/badges/installer.svg) ![license](docs/badges/license.svg)

[تنزيل التعريفات](../../releases) · [قائمة التعريفات](docs/DRIVERS.md) · [سجل التعديلات](docs/PATCH-ANALYSIS.md) · [فروقات الإصدارات](docs/UPSTREAM.md) · [الترخيص](LICENSE)

[简体中文](README.md) · [繁體中文](README.zh-TW.md) · [English](README.en.md) · [한국어](README.ko.md) · [Français](README.fr.md) · [日本語](README.ja.md) · [Deutsch](README.de.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md) · [Русский](README.ru.md) · [**العربية**](README.ar.md)

</div>

---

## نظرة عامة

حزمة تعريفات مخصصة لـ ChromeBook / ChromeBox، تضم 36 تعريفًا وتدعم 171 معرفًا للعتاد.

تم تكييف المشروع مع الأجهزة المختلفة، ويتضمن تعريفات إعداد عتاد مخصصة مثل الصوت.

| العنصر | المحتوى |
|---|---|
| التعريفات | 36 تعريفًا، تدعم 171 جهازًا |
| الأجهزة | متحكمات الصوت، codec، مضخمات الصوت، لوحات اللمس، شاشات اللمس، بصمات الأصابع، الكاميرات، ناقل EC، DPTF |
| المنصات | Intel Skylake حتى Alder Lake، وAMD Rembrandt / Phoenix |
| الملفات | ملفات `INF` + `SYS` + `CAT` خام، دون أرشيفات أو مثبتات ذاتية الاستخراج |
| الأدوات | Microsoft DPInst 2.1 وInno Setup 6 |

## متطلبات البيئة
1. Windows 10 X64 إصدار 1607 أو أحدث
2. Windows 11 بتحديث يوليو 2026 أو أحدث: يجب تعطيل "سياسة الشهادة المتقاطعة لسلامة التعليمات البرمجية":
    ```pwsh
    CiTool.exe --remove-policy "{8F9CB695-5D48-48D6-A329-7202B44607E3}"
    ```


الشروط التالية **غير مطلوبة**:
  1. **لا حاجة** إلى تعطيل SecureBoot
  2. **لا حاجة** إلى تفعيل وضع الاختبار
  3. **لا حاجة** إلى تعطيل "قائمة حظر تعريفات Microsoft الضعيفة"

## تنبيهات المخاطر
1. تثبيت Windows على Chromebook قد يؤدي إلى تعطل الجهاز بالكامل (Brick)
2. لم تُختبر هذه التعريفات اختبارًا كافيًا، والاستخدام على مسؤولية المستخدم


## طريقة التثبيت

1. نزّل `ChromeBook-Windows-Driver-<الإصدار>-x64.exe` من [Releases](../../releases)
2. انقر بزر الفأرة الأيمن واختر التشغيل كمسؤول، ثم أعد التشغيل بعد اكتمال التثبيت

## عملية التثبيت

1. يستورد المثبت أولًا جذور التوقيع، بما في ذلك استكمال شهادات CA المدمجة في Windows
2. يستورد شهادة الاختبار وجذر CA المتقاطع الموثوق المستخدمين لتوقيع التعريفات
3. يستدعي DPInst بالتسلسل؛ ويتم تخطي التعريفات التي سبق تثبيت الإصدار نفسه منها

يدعم x64 فقط، ولا توجد حزم تعريفات لنواة Windows a64 أو x32.

## بنية المشروع

```
.
├── drivers/             التعريفات نفسها، مصنفة إلى audio codec amp bus input camera system
├── installer/           Install.iss (سكربت التغليف)، payload.list (ترتيب التثبيت)
├── scripts/             preflight، التثبيت، الإزالة، استيراد شهادات الجذر
├── certs/               مثبت جذر التوقيع
├── reference/originals/ حزم CoolStar الرسمية الأصلية، للمقارنة
├── src/ssm4567/         الكود المصدري لتعريف مضخم SSM4567
├── tools/               DPInst، مولّد التوثيق، مقارنة الملفات الثنائية
└── docs/                قائمة التعريفات، سجل التعديلات، حالة التوقيع، فروقات الإصدارات
```

## قائمة التعريفات

| الفئة | التعريف | الإصدار |
|---|---|---|
| الصوت | `csaudiosstavs` | 1.0.4.0 |
| الصوت | `csaudiointcsof` | 1.0.5.1 |
| الصوت | `csaudioamdsof` | 1.0.1.0 |
| الصوت | `ssm4567` | 1.0.1 |
| Codec | `nau8825` | 1.0.1.0 |
| Codec | `nau88l25rvp` | 17.51.14.673 |
| Codec | `cs42l42` | 1.0.0.0 |
| Codec | `da7219` | 1.0.1.0 |
| Codec | `rt5682` | 1.0.2.0 |
| Codec | `rt5682s` | 1.0.1.0 |
| Codec | `croseccodec` | 1.0.1.0 |
| مضخمات الصوت | `max98357a` | 1.0.3.0 |
| مضخمات الصوت | `max98390` | 1.0.1.0 |
| مضخمات الصوت | `opengmaxcodec` | 1.0.1.0 |
| مضخمات الصوت | `rt1011` | 1.0.1.0 |
| مضخمات الصوت | `rt1015` | 1.0.1.0 |
| مضخمات الصوت | `rt1019` | 1.0.0.0 |
| الناقل والنظام | `acpbus` | 1.0.0.0 |
| الناقل والنظام | `cbtable` | 1.0.1.0 |
| الناقل والنظام | `crosecbus` | 2.1.0.0 |
| الناقل والنظام | `croseci2c` | 1.0.2.0 |
| الناقل والنظام | `crosectypec` | 1.0.1.0 |
| الناقل والنظام | `sklhdaudbus` | 1.0.5.0 |
| الناقل والنظام | `intelpmc` | 1.0.0.0 |
| الناقل والنظام | `inteltcss` | 1.0.0.0 |
| الناقل والنظام | `iaLPSS2_SPI` | 30.100.1633.03 |
| الناقل والنظام | `iaLPSS2_UART2` | 5.123.1.1023 |
| الناقل والنظام | `dptf_acpi` | 8.6.10401.9906 |
| الإدخال والكاميرات | `crostouchpad-synaptics` | 4.1 |
| الإدخال والكاميرات | `crostouchpad-cypress` | 4.1 |
| الإدخال والكاميرات | `crostouchpad-cypress-smbus` | 4.1 |
| الإدخال والكاميرات | `crostouchpad-atmel` | 4.1 |
| الإدخال والكاميرات | `crostouchpad-elan` | 4.1 |
| الإدخال والكاميرات | `crosfingerprint` | 1.0.0.0 |
| الإدخال والكاميرات | `ov5675` | 63.22000.0.13186 |
| الإدخال والكاميرات | `iaisp64_46xx_ADL` | 63.22000.10.18461 |

ملاحظة: يستخدم `nau88l25rvp` و`nau8825` معرف العتاد نفسه `ACPI\10508825`، ويُستخدم إصدار CoolStar افتراضيًا.




## دليل البناء

استخدم [Inno Setup 6](https://jrsoftware.org/isinfo.php) لبناء حزمة التثبيت.

```bat
:: اختياري، للتحقق من عدم وجود ملفات ناقصة في payload
powershell -ExecutionPolicy Bypass -File scripts\preflight.ps1

ISCC.exe installer\Install.iss
ISCC.exe /DMyAppVersion=27.01.01 installer\Install.iss
```


## ترخيص المصدر المفتوح

يُوزَّع هذا المشروع بموجب [ترخيص MIT](LICENSE).

تعود حقوق ملفات تعريفات التشغيل الثنائية إلى الشركات المصنعة الأصلية، ولا تشملها رخصة MIT:

| المكوّن | الترخيص |
|---|---|
| تعريفات الصوت من CoolStar | ترخيص تجاري، يُحسب لكل جهاز |
| `src/ssm4567` | `src/ssm4567/LICENSE.txt` |
| `tools/dpinst/dpinst.exe` | Microsoft، يُوزَّع مع WDK |
| ChromeOS EC ولوحات اللمس والكاميرات وDPTF وغيرها | الشركات المصنعة المعنية |

تغطي MIT فقط الأجزاء المضافة في هذا المستودع، ولا تغيّر حالة ترخيص المكونات المذكورة أعلاه.

لا يوجد أي ارتباط بين هذا المستودع وGoogle أو CoolStar أو أي شركة مصنعة للعتاد.
