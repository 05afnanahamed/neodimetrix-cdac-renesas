import { createContext, useContext, useState, ReactNode } from "react";

export type Lang = "en" | "ta" | "hi";
// NOTE: Tamil and Hindi strings are machine-drafted and need review by a native speaker / health worker before real use.
const D: Record<Lang, Record<string, string>> = {
  en: {
    title: "My child's growth", subtitle: "Simple growth check for parents",
    login_title: "Parent sign in", bcn: "Birth certificate number", dob: "Child's date of birth",
    send_code: "Send me a code", code: "6-digit code", verify: "Sign in", change: "Start again",
    code_sent: "If the details match, a code has been sent.", demo_code: "Demo only: your code is",
    on_track: "On track", on_track_msg: "Your child's latest check looks fine. Keep going to the health centre for regular checks.",
    attention: "Needs attention", attention_msg: "Please visit your health worker or health centre soon so they can look at your child.",
    no_data: "No check yet", no_data_msg: "There is no measurement yet. Visit the health centre for the first check.",
    last_visit: "Last check", weight: "Weight", length: "Length", kg: "kg", cm: "cm",
    chart_title: "Weight over time", chart_x: "Date of check", chart_y: "Weight (kg)", chart_sum: "Latest weight",
    notice: "This is a screening aid, not a diagnosis. Please talk to your health worker.",
    sign_out: "Sign out", language: "Language", error_login: "Those details did not work. Please check and try again.",
    staff: "Health staff sign in", demo_fill: "Fill in the demo child", points: "checks", first: "First weight", change_w: "Change",
  },
  ta: {
    title: "என் குழந்தையின் வளர்ச்சி", subtitle: "பெற்றோருக்கான எளிய வளர்ச்சி பார்வை",
    login_title: "பெற்றோர் உள்நுழைவு", bcn: "பிறப்புச் சான்றிதழ் எண்", dob: "குழந்தையின் பிறந்த தேதி",
    send_code: "எனக்கு குறியீடு அனுப்பு", code: "6 இலக்க குறியீடு", verify: "உள்நுழை", change: "மீண்டும் தொடங்கு",
    code_sent: "விவரங்கள் பொருந்தினால் குறியீடு அனுப்பப்பட்டுள்ளது.", demo_code: "டெமோ மட்டும்: உங்கள் குறியீடு",
    on_track: "சரியான பாதையில்", on_track_msg: "உங்கள் குழந்தையின் சமீபத்திய பரிசோதனை நன்றாக உள்ளது. தொடர்ந்து சுகாதார நிலையத்தில் பரிசோதனை செய்யுங்கள்.",
    attention: "கவனம் தேவை", attention_msg: "விரைவில் உங்கள் சுகாதாரப் பணியாளர் அல்லது சுகாதார நிலையத்தைச் சந்தியுங்கள்.",
    no_data: "இன்னும் பரிசோதனை இல்லை", no_data_msg: "இன்னும் அளவீடு இல்லை. முதல் பரிசோதனைக்கு சுகாதார நிலையத்திற்குச் செல்லுங்கள்.",
    last_visit: "கடைசி பரிசோதனை", weight: "எடை", length: "நீளம்", kg: "கி.கி", cm: "செ.மீ",
    chart_title: "காலப்போக்கில் எடை", chart_x: "பரிசோதனை தேதி", chart_y: "எடை (கி.கி)", chart_sum: "சமீபத்திய எடை",
    notice: "இது ஒரு ஆரம்பக் கண்காணிப்பு உதவி மட்டுமே, மருத்துவ நோயறிதல் அல்ல. உங்கள் சுகாதாரப் பணியாளருடன் பேசுங்கள்.",
    sign_out: "வெளியேறு", language: "மொழி", error_login: "இந்த விவரங்கள் பொருந்தவில்லை. சரிபார்த்து மீண்டும் முயலவும்.",
    staff: "சுகாதாரப் பணியாளர் உள்நுழைவு", demo_fill: "டெமோ குழந்தையின் விவரங்களை நிரப்பு", points: "பரிசோதனைகள்", first: "முதல் எடை", change_w: "மாற்றம்",
  },
  hi: {
    title: "मेरे बच्चे का विकास", subtitle: "माता-पिता के लिए आसान विकास जाँच",
    login_title: "अभिभावक साइन इन", bcn: "जन्म प्रमाणपत्र संख्या", dob: "बच्चे की जन्म तिथि",
    send_code: "मुझे कोड भेजें", code: "6 अंकों का कोड", verify: "साइन इन", change: "फिर से शुरू करें",
    code_sent: "विवरण मेल खाने पर कोड भेज दिया गया है।", demo_code: "केवल डेमो: आपका कोड",
    on_track: "सही रास्ते पर", on_track_msg: "आपके बच्चे की ताज़ा जाँच ठीक दिख रही है। स्वास्थ्य केंद्र पर नियमित जाँच कराते रहें।",
    attention: "ध्यान देने की ज़रूरत", attention_msg: "कृपया जल्द ही अपने स्वास्थ्य कार्यकर्ता या स्वास्थ्य केंद्र से मिलें।",
    no_data: "अभी कोई जाँच नहीं", no_data_msg: "अभी कोई माप नहीं है। पहली जाँच के लिए स्वास्थ्य केंद्र जाएँ।",
    last_visit: "पिछली जाँच", weight: "वज़न", length: "लंबाई", kg: "किग्रा", cm: "सेमी",
    chart_title: "समय के साथ वज़न", chart_x: "जाँच की तारीख", chart_y: "वज़न (किग्रा)", chart_sum: "ताज़ा वज़न",
    notice: "यह केवल एक स्क्रीनिंग सहायता है, निदान नहीं। कृपया अपने स्वास्थ्य कार्यकर्ता से बात करें।",
    sign_out: "साइन आउट", language: "भाषा", error_login: "ये विवरण सही नहीं हैं। कृपया जाँचकर फिर कोशिश करें।",
    staff: "स्वास्थ्य कर्मचारी साइन इन", demo_fill: "डेमो बच्चे का विवरण भरें", points: "जाँचें", first: "पहला वज़न", change_w: "बदलाव",
  },
};
const Ctx = createContext<{ lang: Lang; setLang: (l: Lang) => void; t: (k: string) => string }>(null as any);
export const useT = () => useContext(Ctx);
export function I18nProvider({ children }: { children: ReactNode }) {
  const [lang, setL] = useState<Lang>((localStorage.getItem("ndm_lang") as Lang) || "en");
  const setLang = (l: Lang) => { localStorage.setItem("ndm_lang", l); document.documentElement.lang = l; setL(l); };
  const t = (k: string) => D[lang][k] ?? D.en[k] ?? k;
  return <Ctx.Provider value={{ lang, setLang, t }}>{children}</Ctx.Provider>;
}
