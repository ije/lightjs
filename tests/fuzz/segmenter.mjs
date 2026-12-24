import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'
import { join } from 'node:path'
import { run } from './run.mjs'

const generate = (samples, rounds) => String.raw`
// Mix unspaced phrases, script changes and punctuation. Probe UTF-16 indices
// before and after iteration, including inside combining and surrogate pairs.
const texts = ${JSON.stringify(Object.entries(samples).map(([locale, s]) => [locale, typeof s === 'string' ? s.split(' ') : s, Array.isArray(s)]))}
const between = ['', '', '', ' ', '。', '！', '？', '、', '，', '・', '「', '」', '…', '\r\n', '\u200b', '👩‍💻', '𠮷', 'abc', '123', '１２', '๓', '3.14', '-']
for (const [locale, words, complete] of texts) {
  const modes = ['word', 'grapheme', 'sentence'].map(granularity => new Intl.Segmenter(locale, { granularity }))
  const originals = complete ? words.length : 0
  for (let i = 0; i < originals + ${rounds}; i++) {
    let input = i < originals ? words[i] : pick(words)
    if (i >= originals) {
      for (let n = 1 + rnd(5); n--;)
        input += (rnd(2) ? pick(between) : '') + pick(rnd(4) ? words : pick(texts)[1])
    }
    const index = rnd(input.length)
    for (const mode of modes) {
      const parts = mode.segment(input)
      const hit = parts.containing(index)
      if (hit.input !== input) throw input
      let out = ''
      for (const part of parts) {
        if (part.input !== input) throw input
        out += part.index + (part.isWordLike === undefined ? ':' : part.isWordLike ? '+' : '-') + part.segment + '|'
      }
      const again = parts.containing(rnd(input.length))
      add([input, out, hit.index, hit.segment, hit.isWordLike, again.index, again.segment, again.isWordLike].join('/'))
    }
  }
}
done()
`

const segmenter = generate({
  zh: '我在 清华大学 北京大学生 南京市 长江大桥 北京烤鸭 西安 旅行 早饭 上海 外滩 看电影 朋友 回家 ' +
    '听音乐 明天 天气预报 下雨了 他们 一起 走路 去学校 他喜欢 喝咖啡 新年快乐 熊猫 先生 谢谢你 ' +
    '人工智能 深度学习 自然语言处理 计算机科学 开源软件 测试用例 你好世界 欢迎光临 中国人民银行 ' +
    '手机号码 价格 三百二十元 星期三',
  'zh-Hant': '我們 臺灣 台北市 大學生 捷運 車站 明天 今天 很開心 天氣 很好 中文分詞 簡體 繁體 廣東話 學習 ' +
    '語言 香港 電腦 資訊 科技 這裡 朋友 謝謝 歡迎 你們 晚上 一起 吃飯 喝茶 圖書館 看書 貓咪 ' +
    '高鐵 火車站',
  th: 'สวัสดีทุกคน ฉันชอบ ภาษาไทย กรุงเทพมหานคร ยินดีต้อนรับ ประเทศไทย สบายดีไหม ขอบคุณมาก ' +
    'วันนี้ ตอนเย็น พรุ่งนี้ อากาศดี ฝนตก โรงเรียน นักศึกษา มหาวิทยาลัยเชียงใหม่ ' +
    'เรียนภาษาอังกฤษ เขียนโปรแกรม ทดสอบระบบ ตัดคำ ประโยคนี้ ไม่มีช่องว่าง เดินทางไป ' +
    'เที่ยวทะเล รถไฟฟ้า ไปตลาด ซื้อของ กินข้าว อาหารไทย น้ำปลา ผัดไทย ข้าวมันไก่ ชาเย็น ' +
    'แมวเหมียว เด็กๆ เร็วๆ กรุงเทพฯ ฯลฯ ค่ะ ครับ',
  ja: '私は 私たち 今日 明日 昨日 朝ご飯 東京駅 大阪 京都大学 日本語 勉強しています 猫が 好きです ' +
    '犬と 散歩する 見ました ありがとう ございます お元気ですか 美味しい お茶 寿司 食べたい 友達 ' +
    'に会う 電車で 行きます 帰りたい 天気予報 雨が降る 桜の花 とても きれいです 株式会社 図書館 学校 ' +
    '先生 時々 色々 人々 おはよう また明日 カタカナ テスト コンピューター コーヒー ショップ スーパー ' +
    'マーケット アイスクリーム データ ベース プログラミング ソフトウェア 東京タワー ゲーム すし ' +
    'か\u3099っこう'
}, 12000)

const segmenterSentences = generate({
  zh: '大熊猫喜欢吃竹子 今天下午三点开会 我住在上海市浦东新区 坐地铁去博物馆 成都的火锅真好吃 故宫和长城 ' +
    '这本书很有意思 小朋友们在操场上踢足球 最近在学写汉字 红色的苹果 新能源汽车 武汉长江大桥 手机支付 ' +
    '今年的春节 北京欢迎你 信息技术有限公司 南京大学图书馆 中秋节快乐 大数据分析 一杯热茶 这家餐厅很好吃 ' +
    '高速铁路 中国科学院研究生院 我爱中华人民共和国 上海交通大学 广州深圳 公共交通 银行账户 ' +
    '计算机程序设计 语言模型可以理解中文',
  'zh-Hant': '臺北車站 我喜歡學中文 珍珠奶茶 明天一起去爬山 觀光客很多 去海邊散步 圖書館裡有很多書 請問現在幾點了 ' +
    '今天是星期五 生意興隆 這是一個測試 電子郵件地址 高雄市政府 臺灣的風景很漂亮 搭乘捷運 中華民國 ' +
    '國際機場 學生們正在上課 臺北一〇一大樓 機器學習 人工智慧 國立臺灣大學 新年快樂世界和平',
  th: 'สวัสดีตอนเช้านะครับ ประเทศไทยมีภาษาของตัวเอง ฟังเพลงไทย อากาศวันนี้ดีมาก ' +
    'ฉันกำลังเรียนภาษาไทยอยู่ ขอบคุณสำหรับความช่วยเหลือ เด็กนักเรียนอ่านหนังสือที่โรงเรียน ' +
    'ขอน้ำเปล่าหนึ่งขวด ช้างไทยเดินในป่า ฉันชอบดื่มกาแฟตอนเช้า กรุณารอสักครู่ ' +
    'ฉันอยากไปเที่ยวญี่ปุ่น ร้านอาหารริมแม่น้ำ ขอให้โชคดี ตำรวจจราจร พระอาทิตย์ตกดิน ' +
    'ปัญญาประดิษฐ์และการเรียนรู้ของเครื่อง ระบบปฏิบัติการคอมพิวเตอร์ ฉันจะกลับบ้านตอนเย็น ' +
    'เราไปดูหนังกันไหม นักเรียนและคุณครู น้ำท่วมกรุงเทพฯ ตลาดนัดจตุจักร มะม่วงกับข้าวเหนียว ' +
    'สามารถพูดภาษาจีนได้',
  ja: '今日はとてもいい天気ですね 私は日本語を勉強しています 東京大学の学生です 京都駅から新幹線で帰ります ' +
    '寿司とラーメンが好きです すみません今何時ですか 明日は学校に行きません 日本語の文章を分割します ' +
    '漢字とひらがなとカタカナ ここで写真を撮ってもいいですか 雨が降っています 美しい富士山 毎朝新聞を読む ' +
    '公園で遊ぶ 小さな子供 コンビニで買い物をした 毎日コーヒーを飲みます 東京都新宿区 お疲れ様でした ' +
    'よろしくお願いします サッカー日本代表 インターネット検索 エンジニアです ｶﾀｶﾅのﾃｽﾄ ' +
    'パンケーキが美味しい ありがとう世界 大阪に行ったことがあります 図書館で本を読みます 私の名前は田中です ' +
    'すもももももももものうち おやすみなさい すばらしい一日を'
}, 500)

const segmenterDictionary = generate({
  zh: [
    '一二三四五六七八九十十一', '医学研究人员正在分析结果。', '科学家发明了一种诊断方法。',
    '东南亚的气候变化', '乌鲁木齐国际机场', '世界卫生组织发表声明', '无人驾驶汽车的传感器', '按兵不动', '得过这种病'
  ],
  'zh-Hant': [
    '而有些許的雪', '花上幾年時間', '醫學院發明的新型診斷方法', '瑞典學院常任秘書',
    '諾貝爾文學獎', '糖尿病的研究結果', '寄了電子郵件給合作夥伴'
  ],
  th: [
    'เลมิวซ์เคยทำได้', 'โรเบิร์ตปฏิเสธ', 'ทราฟัลการ์', 'โอเรกอน', 'เครื่องพิมพ์อิงค์เจ็ต',
    'คลื่นแม่เหล็กไฟฟ้า', 'ภูมิศาสตร์เศรษฐกิจ', 'ไฮโดรเจนเพอร์ออกไซด์', 'เนื้อเยื่อกล้ามเนื้อ', 'เวอร์จิเนียตะวันตก'
  ],
  ja: [
    '物流上の理由', 'スタンフォード大学', '安全保障上のリスク', 'しなければなりません', 'デジタルカメラ',
    'カメラテスト', 'アアイウエオ', 'アアアアアアアアアア', 'ｶﾀｶﾅﾃｽﾄ', 'ﾃﾞｼﾞﾀﾙｶﾒﾗ', 'ｶﾞｯﾂﾎﾟｰｽﾞ',
    'カ\u3099ラス', 'ありか\u3099とう', 'スーパーコンピューター', '気象庁は地震の情報を発表した。'
  ]
}, 1000)

// FLORES=/path/to/flores200_dataset make testfuzz GROUPS=segmenterFlores
const cases = { segmenter, segmenterSentences, segmenterDictionary }
if (process.env.FLORES) {
  const languages = { zh: 'zho_Hans', 'zh-Hant': 'zho_Hant', th: 'tha_Thai', ja: 'jpn_Jpan' }
  for (const split of ['dev', 'devtest']) {
    for (const [locale, language] of Object.entries(languages)) {
      const path = join(process.env.FLORES, split, language + '.' + split)
      const lines = readFileSync(path, 'utf8').trimEnd().split(/\r?\n/)
      cases['segmenterFlores ' + split + ' ' + locale] = generate({ [locale]: lines }, 250)
    }
  }
}

export default cases

export function checks() {
  for (const [granularity, input, locale = 'en'] of [
    ['word', "I can't pay O’Neil 1,234.56. 'Hi' x_y a.b 3.a a..b ٤٫٥ end'"],
    ['word', "e\u0301'cole אב\"ג אב' 𐐀’𐐁 1.2.3 👩‍💻 a_\u0301"],
    ['word', '你好世界！我爱北京天安门。中国人民和中国人。今天天气很好。', 'zh'],
    ['word', '中华人民共和国万岁！李白是唐代著名的诗人。读万卷书，行万里路。', 'zh'],
    ['word', '一二三 一二三四五六七八九十 中文𠮷野家', 'zh'],
    ['word', '繁體中文測試：臺北市政府。', 'zh-Hant'],
    ['word', '花上幾年，而有些許的雪。', 'zh-Hant'],
    ['word', '星期四 中南半岛时间 07:00:00 中歐標準時間 米国太平洋夏時間', 'zh'],
    ['word', '々', 'ja'],
    ['word', '物流上の理由 スタンフォード大学 ﾃﾞｶﾀｶﾅﾃｽﾄ ﾃﾞｼﾞﾀﾙｶﾒﾗ カ\u3099ラス', 'ja'],
    ['word', 'こんにちは世界你好世界 a々b 人々 時々 𠮷々 々𠮷 。々', 'ja'],
    ['word', 'สวัสดีครับ ยินดีต้อนรับสู่ประเทศไทย ฉันรักภาษาไทย', 'th'],
    ['word', 'ตากลม นั่งตากลม ดวงตากลม', 'th'],
    ['word', 'ทราฟัลการ์ โอเรกอน คลื่นแม่เหล็กไฟฟ้า ไฮโดรเจนเพอร์ออกไซด์', 'th'],
    ['word', 'คนดี เด็กๆไปโรงเรียน ทดสอบการตัดคำภาษาไทยฯลฯ', 'th'],
    ['word', '🌏中文分词测试123ABC ภาษาไทยEnglish中文 สวัสดีโลก!'],
    ['grapheme', '你好世界 สวัสดีครับ'],
    ['sentence', '你好世界。สวัสดีครับ!'],
    ['sentence', 'It costs 1.25. Next! “Really?” I paid .50.\r\nDone.'],
    ['sentence', 'The U.S. dollar. lower case. 42 items! Next. 42'],
    ['grapheme', 'a\u200db É e\u0301 👨🏽‍👩‍👧 🇳🇱🇸🇪 각 क्‍ष\r\n']
  ]) {
    const expected = [...new Intl.Segmenter(locale, { granularity }).segment(input)]
    const actual = run(`
    const parts = new Intl.Segmenter('${locale}', { granularity: '${granularity}' }).segment(${JSON.stringify(input)})
    const all = [...parts]
    for (let i = all.length - 1; i >= 0; i--) {
      const { index, segment, isWordLike } = all[i]
      for (let j = 0; j < segment.length; j++) {
        const part = parts.containing(index + j)
        if (part.index !== index || part.segment !== segment || part.isWordLike !== isWordLike) throw index + j
      }
    }
    print(JSON.stringify(all))
  `)
    assert.deepEqual(JSON.parse(actual), expected)
  }

  // Segments of mixed Thai and CJK text must stay inside the input.
  assert.equal(run(String.raw`
  const words = new Intl.Segmenter('en', { granularity: 'word' })
  for (const s of ['ัเスルカ', 'ัไオーストラリアオーストラリア', 'ัเ北京大学', 'ไภาษาไทยカタカナ'])
    print(Array.from(words.segment(s), x => x.segment).join('') === s)
`), 'true\ntrue\ntrue\ntrue')

  // Segments.containing gives the segment of a forward pass for any order.
  assert.equal(run(`
  const text = 'The cat. \\u0e2a\\u0e27\\u0e31\\u0e2a\\u0e14\\u0e35\\u0e04\\u0e23\\u0e31\\u0e1a \\u6f22\\u5b57\\u3005 \\ud83c\\uddeb\\ud83c\\uddf7\\ud83c\\udde9e\\u0301! '.repeat(60)
  let bad = 0
  for (const granularity of ['grapheme', 'word', 'sentence']) {
    const segments = new Intl.Segmenter('en', { granularity }).segment(text), starts = []
    for (const s of segments) for (let i = 0; i < s.segment.length; i++) starts.push(s.index)
    for (let i = text.length; i--;) if (segments.containing(i).index !== starts[i]) bad++
    for (let i = 0; i < text.length; i++) if (segments.containing(i * 911 % text.length).index !== starts[i * 911 % text.length]) bad++
  }
  const long = new Intl.Segmenter('en').segment('abcde'.repeat(40000)), start = performance.now()
  for (let i = 0; i < 5000; i++) long.containing(199999 - i)
  print(bad, performance.now() - start < 1000)
`), '0 true')
}
