BornoBlazeT  -  Windows Bangla Phonetic Input Method (IME)
Author: Najim Hossain

এটা কী?
  আপনার BornoBlaze টাইপিং ইঞ্জিন (src/engine - অপরিবর্তিত) এখন Windows-এর আসল IME (Text Services Framework)।
  Notepad, Word, Chrome, Edge, VS Code, Telegram, Office - যেকোনো সফটওয়্যারে ইংরেজি অক্ষরে
  বাংলা টাইপ করা যাবে (ami -> আমি)।

কীবোর্ড (Qt অ্যাপের মতোই)
  a-z, 0-9, চিহ্ন   : লিখতে থাকুন, নিচে সাজেশন পপআপ আসবে
  Space / Enter      : শব্দ কমিট + স্পেস / নতুন লাইন
  Tab / Shift+Tab    : পরের / আগের সাজেশন   (Down / Up arrow-ও চলে)
  Backspace          : একটা অক্ষর মুছুন
  Esc                : বাতিল
  Shift              : বড় হাতের অক্ষর (Caps Lock ইচ্ছে করে অগ্রাহ্য করা হয়)
  ইংরেজি লিখতে        : Win+Space দিয়ে অন্য কীবোর্ডে যান

বানানো (Windows-এ)
  দরকার: Visual Studio 2022 (বা Build Tools) + "Desktop development with C++", এবং CMake।
  1) build.bat ডাবল ক্লিক (বা Developer Command Prompt থেকে চালান)
     -> dist\x64\BornoBlazeT.dll  এবং  dist\x86\BornoBlazeT.dll
  VS না থাকলে: প্রজেক্টটা GitHub-এ push করুন; .github/workflows/build.yml নিজে নিজে বানিয়ে
  "BornoBlazeT-windows" artifact দেবে (DLL + install.bat)।

ইনস্টল
  1) install.bat-এ রাইট ক্লিক -> Run as administrator
  2) Settings -> Time & language -> Language & region -> Bangla (Bangladesh)
     (না থাকলে Add a language) -> Language options -> Add a keyboard -> BornoBlazeT
     (Bangla (India) হলে ওটার নিচেও BornoBlazeT পাবেন)
  3) Win+Space দিয়ে BornoBlazeT বেছে নিন। না দেখালে sign out/in করুন।

আনইনস্টল: uninstall.bat (Administrator)।

ফাইল
  src/engine/        আপনার আসল ইঞ্জিন (অপরিবর্তিত)
  src/ime_core.*     ইঞ্জিন <-> IME সংযোগ (Qt ছাড়া)
  src/tsf/           Windows TSF কোড: text_service, candidate_window (সাজেশন পপআপ), dllmain (রেজিস্ট্রেশন)
  res/               কলপুরুষ ফন্ট (DLL-এর ভিতরে এমবেড), আইকন, ভার্সন ইনফো
  tests/core_test.cpp ইঞ্জিন টেস্ট (Linux/Windows যেকোনোটায় চলে)

পপআপের রঙ বদলাতে: src/tsf/candidate_window.cpp এর উপরে palette অংশ।
কীবোর্ড আচরণ বদলাতে: src/tsf/text_service.cpp -> HandleKey()।

জানা সীমাবদ্ধতা
  - কীবোর্ড US লেআউট ধরে নেওয়া হয়েছে (OEM কী-র জন্য)।
  - পুরনো Win32 কনসোল (cmd.exe) TSF সাপোর্ট করে না; Windows Terminal/অন্যগুলোয় চলে।
  - পপআপ সাধারণ উইন্ডো, তাই কিছু Store/UWP অ্যাপে না-ও দেখা যেতে পারে (লেখা ঠিকই হবে)।
