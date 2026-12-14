#ifndef R36S_WORDPET_VOCAB_H
#define R36S_WORDPET_VOCAB_H

struct VocabEntry {
    const char *word;
    const char *meaning;
};

static const VocabEntry kVocab[] = {
    {"apple", "苹果"},       {"banana", "香蕉"},     {"orange", "橙子"},
    {"book", "书"},          {"pencil", "铅笔"},     {"school", "学校"},
    {"teacher", "老师"},     {"student", "学生"},    {"friend", "朋友"},
    {"family", "家庭"},      {"water", "水"},        {"milk", "牛奶"},
    {"bread", "面包"},       {"rice", "米饭"},       {"egg", "鸡蛋"},
    {"cat", "猫"},           {"dog", "狗"},          {"bird", "鸟"},
    {"fish", "鱼"},          {"horse", "马"},        {"tiger", "老虎"},
    {"lion", "狮子"},        {"panda", "熊猫"},      {"elephant", "大象"},
    {"monkey", "猴子"},      {"red", "红色"},        {"blue", "蓝色"},
    {"green", "绿色"},       {"yellow", "黄色"},     {"black", "黑色"},
    {"white", "白色"},       {"big", "大的"},        {"small", "小的"},
    {"fast", "快的"},        {"slow", "慢的"},       {"happy", "快乐的"},
    {"sad", "伤心的"},       {"hot", "热的"},        {"cold", "冷的"},
    {"sun", "太阳"},         {"moon", "月亮"},       {"star", "星星"},
    {"sky", "天空"},         {"rain", "雨"},         {"snow", "雪"},
    {"wind", "风"},          {"house", "房子"},      {"car", "汽车"},
    {"train", "火车"},       {"plane", "飞机"},      {"ship", "轮船"},
    {"road", "道路"},        {"city", "城市"},       {"park", "公园"},
    {"tree", "树"},          {"flower", "花"},       {"grass", "草"},
    {"music", "音乐"},       {"game", "游戏"},       {"dream", "梦想"},
};

#define VOCAB_COUNT ((int)(sizeof(kVocab) / sizeof(kVocab[0])))
#define ROUND_QUESTIONS 10

#endif
