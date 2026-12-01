#include "stdafx.h"

// ============================================================================
// 第一层类：联系信息 (内嵌子类)
// ============================================================================
class ContactInfo
{
public:
	StrW city;               // 城市 (白易原生宽文本 StrW / UTF-16)
	StrA phone;              // 电话 (白易原生窄文本 StrA / UTF-8)
	int zipCode;             // 邮政编码 (基本整型)

public:
	ContactInfo() : zipCode(0) {}
	ContactInfo(c_StrW _city, c_StrA _phone, int _zip)
		: city(_city), phone(_phone), zipCode(_zip) {}

	// ------------------------------------------------------------------------
	// 序列化：直接返回 FB(...) 字节集
	// ------------------------------------------------------------------------
	friend Bytes __FB__(const ContactInfo& a)
	{
		return FB(a.city, a.phone, a.zipCode);
	}

	// ------------------------------------------------------------------------
	// 反序列化：直接接收外层传入的 BR b 切片，一行 deFB(b, ...) 搞定！
	// ------------------------------------------------------------------------
	friend void __deFB__(BR b, ContactInfo& out)
	{
		deFB(b, out.city, out.phone, out.zipCode);
	}

	void Print(c_StrA prefix = "") const
	{
		printf("%s城市: %s, 电话: %s, 邮编: %d\n",
			(char*)prefix, (char*)WtoA(city), (char*)phone, zipCode);
	}
};

// ============================================================================
// 第二层类：用户档案 (外层复合类)
// ============================================================================
class UserProfile
{
public:
	int userId;                              // 用户ID (基本整型)
	StrW userName;                           // 姓名 (宽字符)
	double balance;                          // 账户余额 (浮点型)
	bool isActive;                           // 账户状态 (布尔型)
	ContactInfo primaryContact;              // 第一层自定义类：单一内嵌对象
	Arraybe<ContactInfo> backupContacts;     // 第一层自定义类：对象动态数组
	Arraybe<StrW> tags;                      // 原生变长数组：标签列表

public:
	UserProfile() : userId(0), balance(0.0), isActive(false) {}

	// ------------------------------------------------------------------------
	// 序列化：子对象与子数组直接作为参数送入 FB(...)
	// ------------------------------------------------------------------------
	friend Bytes __FB__(const UserProfile& a)
	{
		return FB(a.userId, a.userName, a.balance, a.isActive,
			a.primaryContact, a.backupContacts, a.tags);
	}

	// ------------------------------------------------------------------------
	// 反序列化：外层直接传入 BR b，一行 deFB(b, ...) 搞定全部字段与子对象解包！
	// ------------------------------------------------------------------------
	friend void __deFB__(BR b, UserProfile& out)
	{
		deFB(b, out.userId, out.userName, out.balance, out.isActive,
			out.primaryContact, out.backupContacts, out.tags);
	}

	void Print() const
	{
		printf("================ 用户档案 ================\n");
		printf("用户ID: %d\n", userId);
		printf("姓名: %s\n", (char*)WtoA(userName));
		printf("余额: %.2f\n", balance);
		printf("激活状态: %s\n", isActive ? "已激活" : "未激活");

		printf("--- 主要联系方式 ---\n");
		primaryContact.Print("  ");

		printf("--- 备用联系人列表 (%d人) ---\n", backupContacts.count);
		for (int i = 0; i < backupContacts.count; i++)
		{
			char prefix[32];
			sprintf_s(prefix, "  [%d] ", i + 1);
			backupContacts[i].Print(prefix);
		}

		printf("--- 标签列表 (%d个) ---\n", tags.count);
		for (int i = 0; i < tags.count; i++)
		{
			printf("  * %s\n", (char*)WtoA(tags[i]));
		}
		printf("==========================================\n\n");
	}
};

void main()
{
	// 对类型测试是否存在__FB__
	static_assert(!be::has__FB__<int>, "int should NOT have custom FB");
	static_assert(be::has__FB__<ContactInfo>, "ContactInfo SHOULD have custom FB");
	static_assert(be::has__FB__<UserProfile>, "UserProfile SHOULD have custom FB");
	static_assert(be::has__FB__<StrA>, "StrA SHOULD have FB");
	static_assert(be::has__FB__<StrW>, "StrW SHOULD have FB");
	static_assert(be::has__FB__<Bytes>, "Bytes SHOULD have FB");
	struct PlainPoint { int x, y; };
	static_assert(!be::has__FB__<PlainPoint>, "PlainPoint should NOT have custom FB");

	be::print("==================================================");
	be::print(" [白易规范] __FB__ 与 __deFB__(BR) 对称机制测试 ");
	be::print("==================================================");

	// 1. 构造具有两层嵌套关系的原始对象数据
	UserProfile origin;
	origin.userId = 10086;
	origin.userName = L"张三 (Alex)";
	origin.balance = 16888.88;
	origin.isActive = true;

	// 设置第一层单一内嵌子对象
	origin.primaryContact = ContactInfo(L"北京市海淀区中关村南大街1号", "13800138000", 100080);

	// 设置第一层对象列表 (嵌套动态数组)
	origin.backupContacts.push(ContactInfo(L"上海市浦东新区张江高科园区", "13900139000", 200120));
	origin.backupContacts.push(ContactInfo(L"深圳市南山区粤海街道高新南一道", "13700137000", 518057));

	// 设置原生变长标签数组
	origin.tags.push(L"白易系统库开发");
	origin.tags.push(L"friend Bytes __FB__");
	origin.tags.push(L"friend void __deFB__(BR b)");

	printf("\n[1] 原始对象 (origin) 数据展示：\n");
	origin.Print();

	// 2. 在类外边直接调用 FB(origin) 进行序列化！
	Bytes packed = FB(origin);

	be::print("[2] 类外直接执行 FB(origin) 序列化成功！");
	be::print("封包二进制总大小:", (int)packed.size, "字节");

	Bytes backupContactsBytes = _FB_Array(origin.backupContacts); // 内部构造成员数组，用于比较所给封包与源尾部的类型标记是否一致
	char backupType = (char)backupContactsBytes.buf[backupContactsBytes.size - 1];
	Bytes tagsBytes = _FB_Array(origin.tags);
	char tagsType = (char)tagsBytes.buf[tagsBytes.size - 1];
	printf(">> [标准规范验证] Arraybe<ContactInfo> 尾部类型标记: '%c' (0x%02X) [预期: 'b' 字节集]\n", backupType, (byte)backupType);
	printf(">> [标准规范验证] Arraybe<StrW> 尾部类型标记: '%c' (0x%02X) [预期: 's' 字符串]\n\n", tagsType, (byte)tagsType);

	// 3. 在类外边直接调用 deFB(packed, restored) 进行反序列化！
	UserProfile restored;
	deFB(packed, restored);

	printf("[3] 类外直接执行 deFB(packed, restored) 反序列化成功：\n");
	restored.Print();

	// 4. 精确一致性校验
	bool match = (restored.userId == origin.userId)
		&& (restored.userName == origin.userName)
		&& (restored.balance == origin.balance)
		&& (restored.isActive == origin.isActive)
		&& (restored.primaryContact.city == origin.primaryContact.city)
		&& (restored.primaryContact.phone == origin.primaryContact.phone)
		&& (restored.primaryContact.zipCode == origin.primaryContact.zipCode)
		&& (restored.backupContacts.count == origin.backupContacts.count)
		&& (restored.tags.count == origin.tags.count);

	for (int i = 0; i < origin.backupContacts.count && match; i++)
	{
		if (restored.backupContacts[i].city != origin.backupContacts[i].city ||
			restored.backupContacts[i].phone != origin.backupContacts[i].phone ||
			restored.backupContacts[i].zipCode != origin.backupContacts[i].zipCode)
		{
			match = false;
		}
	}

	for (int i = 0; i < origin.tags.count && match; i++)
	{
		if (restored.tags[i] != origin.tags[i])
		{
			match = false;
		}
	}

	printf("[4] 校验结果：\n");
	if (match)
	{
		printf(">> [SUCCESS] 验证全部通过！__FB__ 与 __deFB__(const BR&) 对称机制完美工作！<<\n\n");
	} else
	{
		printf(">> [FAILED] 校验失败：数据存在差异！<<\n\n");
	}

	// 5. 验证无 __FB__ 的纯平凡类型（POD 结构体）自动按 sizeof(T) 内存拷贝处理
	be::print("==================================================");
	be::print(" [平凡类型回退验证] 无 __FB__ 的结构体默认按 sizeof(T) 内存拷贝");
	be::print("==================================================");

	PlainPoint ptOrigin; ptOrigin.x = 999; ptOrigin.y = 888;
	Bytes ptBytes = FB(ptOrigin);
	PlainPoint ptRestored;
	deFB(ptBytes, ptRestored);
	printf(">> 单个平凡结构体: 原始值(%d, %d) -> 解包值(%d, %d) [%s]\n",
		ptOrigin.x, ptOrigin.y, ptRestored.x, ptRestored.y,
		(ptRestored.x == 999 && ptRestored.y == 888) ? "SUCCESS" : "FAIL");

	Arraybe<PlainPoint> ptsOrigin;
	PlainPoint p1; p1.x = 10; p1.y = 20; ptsOrigin.push(p1);
	PlainPoint p2; p2.x = 30; p2.y = 40; ptsOrigin.push(p2);
	Bytes ptsBytes = FB(ptsOrigin);
	Arraybe<PlainPoint> ptsRestored;
	deFB(ptsBytes, ptsRestored);
	bool ptsMatch = (ptsRestored.count == 2) && (ptsRestored[0].x == 10 && ptsRestored[0].y == 20)
		&& (ptsRestored[1].x == 30 && ptsRestored[1].y == 40);
	printf(">> 平凡结构体动态数组: 原数(%d) -> 解包数(%d), 元素0(%d,%d), 元素1(%d,%d) [%s]\n\n",
		ptsOrigin.count, ptsRestored.count,
		ptsRestored[0].x, ptsRestored[0].y, ptsRestored[1].x, ptsRestored[1].y,
		ptsMatch ? "SUCCESS" : "FAIL");
}