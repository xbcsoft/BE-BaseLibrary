namespace {

constexpr int64 DEFAULT_CHUNK_SIZE = 512 * 1024; // 默认分片大小 512KB
constexpr DWORD STREAM_SUB_CHUNK   = 65536;      // 单次网络读取子块 64KB
constexpr int   MAX_CHUNK_RETRIES  = 5;          // 单分片最大重试次数

StrA _清理非法文件名(c_StrA name)
{
	if (!name) return "";
	StrA pure = 路径_取文件名(name);
	if (!pure) pure = name;
	pure = 删首尾空(pure);
	const char* badChars = "<>:\"/\\|?*";
	for (size_t i = 0; badChars[i]; ++i) {
		char ch[2] = { badChars[i], 0 };
		pure = 子文本替换(pure, ch, "-");
	}
	return pure;
}

StrA _解析文件名(c_StrA contentDisp, c_StrA url)
{
	StrA fileName;
	if (contentDisp) {
		StrA lower = 到小写(contentDisp);
		ssize_t pStar = 寻找文本(lower, "filename*=");
		if (pStar >= 0) {
			StrA tail = 取文本右边(contentDisp, contentDisp.len() - (size_t)pStar - 10);
			ssize_t semi = 寻找文本(tail, ";");
			if (semi >= 0) tail = 取文本左边(tail, (size_t)semi);
			ssize_t qq = 寻找文本(tail, "''");
			if (qq >= 0) tail = 取文本右边(tail, tail.len() - (size_t)qq - 2);
			tail = 删首尾空(子文本替换(tail, "\"", ""));
			fileName = BEdecode::URL(tail);
		}
		if (!fileName) {
			ssize_t pName = 寻找文本(lower, "filename=");
			if (pName >= 0) {
				StrA tail = 取文本右边(contentDisp, contentDisp.len() - (size_t)pName - 9);
				ssize_t semi = 寻找文本(tail, ";");
				if (semi >= 0) tail = 取文本左边(tail, (size_t)semi);
				tail = 删首尾空(子文本替换(tail, "\"", ""));
				fileName = BEdecode::URL(tail);
			}
		}
	}

	if (!fileName && url) {
		StrA cleanUrl = url;
		ssize_t qPos = 寻找文本(cleanUrl, "?");
		if (qPos >= 0) cleanUrl = 取文本左边(cleanUrl, (size_t)qPos);
		ssize_t hPos = 寻找文本(cleanUrl, "#");
		if (hPos >= 0) cleanUrl = 取文本左边(cleanUrl, (size_t)hPos);
		ssize_t slash = 倒找文本(cleanUrl, "/");
		if (slash >= 0) {
			StrA rawName = 取文本右边(cleanUrl, cleanUrl.len() - (size_t)slash - 1);
			if (rawName) fileName = BEdecode::URL(rawName);
		}
	}

	fileName = _清理非法文件名(fileName);
	if (!fileName) fileName = "download.bin";
	return fileName;
}

} // namespace
