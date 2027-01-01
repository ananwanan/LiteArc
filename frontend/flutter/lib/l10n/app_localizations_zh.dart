// Flutter 3.50 gen-l10n still emits legacy design delegates in its convenience
// list. The app supplies the material_ui delegates explicitly instead.
// ignore_for_file: deprecated_member_use

// ignore: unused_import
import 'package:intl/intl.dart' as intl;

import 'app_localizations.dart';

// ignore_for_file: type=lint

/// The translations for Chinese (`zh`).
class AppLocalizationsZh extends AppLocalizations {
  AppLocalizationsZh([String locale = 'zh']) : super(locale);

  @override
  String get appTitle => '轻匣';

  @override
  String get home => '首页';

  @override
  String get openArchive => '打开压缩包';

  @override
  String get closeArchive => '关闭压缩包';

  @override
  String get homeTitle => '打开压缩包';

  @override
  String get homeBody => '浏览、解压文件，或创建新的压缩包。';

  @override
  String get archiveRoot => '压缩包根目录';

  @override
  String get up => '返回上级';

  @override
  String get name => '名称';

  @override
  String get size => '大小';

  @override
  String get type => '类型';

  @override
  String get modified => '修改时间';

  @override
  String get search => '搜索当前文件夹';

  @override
  String get empty => '此文件夹中没有项目';

  @override
  String get selectAll => '全选';

  @override
  String get cancel => '取消';

  @override
  String get folders => '文件夹';

  @override
  String get more => '下一页文件夹';

  @override
  String get previous => '上一页文件夹';

  @override
  String get language => '语言';

  @override
  String get theme => '主题';

  @override
  String get system => '跟随系统';

  @override
  String get light => '浅色';

  @override
  String get dark => '深色';

  @override
  String get errorTitle => '无法完成请求';

  @override
  String get details => '详情';

  @override
  String get retry => '重试';

  @override
  String get loading => '正在加载';

  @override
  String get file => '文件';

  @override
  String get folder => '文件夹';

  @override
  String get link => '链接';

  @override
  String get other => '其他';

  @override
  String get close => '关闭';

  @override
  String get selectionLimit => '选择区间过多，请使用连续选择或全选。';

  @override
  String status(int count, int selected) {
    return '$count 个项目 · 已选择 $selected 个';
  }

  @override
  String task(String operation, String state, int entries, int ms) {
    return '$operation · $state · $entries 个条目 · $ms 毫秒';
  }

  @override
  String operation(String value) {
    String _temp0 = intl.Intl.selectLogic(value, {
      'open': '打开压缩包',
      'query': '加载目录',
      'page': '加载文件',
      'folders': '加载文件夹',
      'selection': '选择文件',
      'extractAll': '解压全部',
      'extractSelected': '解压选中',
      'compress': '创建压缩包',
      'export': '准备文件',
      'probe': '识别文件类型',
      'directory': '加载本地目录',
      'directoryPage': '加载本地文件',
      'test': '测试压缩包',
      'delete': '删除归档条目',
      'rename': '重命名条目',
      'other': '文件任务',
    });
    return '$_temp0';
  }

  @override
  String taskState(String value) {
    String _temp0 = intl.Intl.selectLogic(value, {
      's1': '等待中',
      's2': '进行中',
      's3': '正在取消',
      's4': '已取消',
      's5': '已完成',
      's6': '失败',
      'other': '未知',
    });
    return '$_temp0';
  }

  @override
  String errorMessage(String value) {
    String _temp0 = intl.Intl.selectLogic(value, {
      'e1': '找不到文件。',
      'e2': '没有访问权限。',
      'e3': '不支持的压缩包格式。',
      'e4': '不支持的压缩方法。',
      'e5': '不支持此操作。',
      'e6': '压缩包无效。',
      'e7': '压缩包已损坏。',
      'e8': '密码错误。',
      'e9': '此压缩包需要密码。',
      'e10': '磁盘空间不足。',
      'e11': '输出已存在。',
      'e12': '操作已取消。',
      'e13': '清理失败。',
      'e14': '已达到资源上限。',
      'e15': '路径编码无效。',
      'e16': '压缩包路径不安全。',
      'e17': '发生输入输出错误。',
      'e18': '压缩包后端报告警告。',
      'e19': '压缩包后端报告错误。',
      'other': '请求失败，请查看详情。',
    });
    return '$_temp0';
  }

  @override
  String get components => '开源组件与许可';

  @override
  String get licenses => '许可证';

  @override
  String get unavailable => '不可用';

  @override
  String get modifiedBuild => '含未提交修改';

  @override
  String get createArchive => '新建压缩包';

  @override
  String get extractAll => '解压全部';

  @override
  String get extractSelected => '解压选中文件';

  @override
  String get extract => '解压';

  @override
  String get password => '密码';

  @override
  String get overwrite => '目标文件已存在时';

  @override
  String get applyToAll => '应用到所有冲突';

  @override
  String get conflictTitle => '目标文件已存在';

  @override
  String get staleAnswer => '此冲突已不再等待回答。';

  @override
  String get cleanupNotice => '操作未完成。解压会回滚新建输出，请检查目标目录及清理错误详情；已存在的文件可能已被替换。';

  @override
  String get addFiles => '添加文件';

  @override
  String get addFolder => '添加文件夹';

  @override
  String get clearInputs => '清空列表';

  @override
  String get inputLimit => '最多允许 4,096 个输入路径。';

  @override
  String inputCount(int count) {
    return '$count 个文件或文件夹';
  }

  @override
  String get formatMethod => '压缩格式 / 方法';

  @override
  String get level => '压缩级别';

  @override
  String get preservePermissions => '保留权限';

  @override
  String get preserveTimestamps => '保留修改时间';

  @override
  String get chooseOutput => '保存位置';

  @override
  String get replaceArchive => '创建成功后替换已有压缩包';

  @override
  String overwritePolicy(String value) {
    String _temp0 = intl.Intl.selectLogic(value, {
      'p0': '询问',
      'p1': '覆盖',
      'p2': '跳过',
      'p3': '重命名',
      'p4': '仅覆盖较旧文件',
      'other': '未知',
    });
    return '$_temp0';
  }

  @override
  String operationStats(String entries, String bytes, String speed, int ms) {
    return '$entries 个条目 · $bytes 字节 · $speed 字节/秒 · $ms 毫秒';
  }

  @override
  String compressionPhase(String value) {
    String _temp0 = intl.Intl.selectLogic(value, {
      'p1': '扫描输入',
      'p2': '写入归档',
      'p3': '完成输出',
      'other': '处理中',
    });
    return '$_temp0';
  }

  @override
  String get taskCenter => '任务中心';

  @override
  String get noTasks => '本次会话尚无任务。';

  @override
  String get clearHistory => '清空记录';

  @override
  String get recentArchives => '最近打开';

  @override
  String get removeRecent => '移除此记录';

  @override
  String get settingsProblem => '设置读取或保存失败，原数据已保留。请查看详情。';

  @override
  String get prepareDrag => '准备拖出';

  @override
  String get dragReady => '拖动文件到目标位置';

  @override
  String get exportCapacityReached =>
      '临时文件总容量已达到 2 GB。闲置文件会自动清理；请关闭外部程序中使用的文件，等待自动清理后重试。';

  @override
  String get exportFiles => '临时文件';

  @override
  String get exportRetention =>
      '临时文件共用 2 GB 总容量。外部打开或拖出的副本在最后一次使用后保留 10 分钟，随后自动清理；占用中的文件会继续重试。导航历史中的嵌套归档会保留。也可手动提前清理。';

  @override
  String get releaseExports => '使用完毕，清理文件';

  @override
  String get settings => '设置';

  @override
  String get back => '后退 (Alt+←)';

  @override
  String get forward => '前进 (Alt+→)';

  @override
  String get menuFile => '文件';

  @override
  String get menuCommands => '命令';

  @override
  String get menuTools => '工具';

  @override
  String get menuFavorites => '收藏夹';

  @override
  String get menuHelp => '帮助';

  @override
  String get notImplemented => '尚未实现';

  @override
  String get noRecentArchives => '暂无最近记录';

  @override
  String get testArchive => '测试';

  @override
  String get viewFile => '查看';

  @override
  String get deleteEntries => '删除';

  @override
  String get findFiles => '查找';

  @override
  String get wizard => '向导';

  @override
  String get information => '信息';

  @override
  String get repairArchive => '修复';

  @override
  String get convertArchive => '转换压缩包';

  @override
  String get renameEntry => '重命名';

  @override
  String get addFavorite => '添加到收藏夹';

  @override
  String get organizeFavorites => '整理收藏夹';

  @override
  String get fileAssociations => '文件关联';

  @override
  String get helpContents => '帮助主题';

  @override
  String get dragOut => '拖出';

  @override
  String get ready => '就绪';

  @override
  String get thisPC => '此电脑';

  @override
  String get browseLocal => '浏览本地文件';

  @override
  String get openFolder => '打开文件夹';

  @override
  String get location => '输入文件夹或压缩包路径';

  @override
  String get refresh => '刷新 (F5)';

  @override
  String get deleteUnavailable => '请选择可写的非加密 ZIP、7z 或 TAR 归档中的条目；临时嵌套归档不支持删除。';

  @override
  String deleteConfirmation(int count) {
    return '删除选中的 $count 项及所选文件夹的全部内容？此操作将重写压缩包，完成后无法撤销。';
  }

  @override
  String get renameNewName => '新名称';

  @override
  String get renameHint => '此操作将重写压缩包。重命名文件夹会同时更新其中所有条目的路径。';

  @override
  String get renameInvalidName => '请输入单个名称，不得含路径分隔符、控制字符，也不能为“.”或“..”。';

  @override
  String get archiveInfoTitle => '压缩包信息';

  @override
  String get archiveInfoPath => '压缩包路径';

  @override
  String get archiveInfoFormat => '检测到的格式';

  @override
  String get archiveInfoArchiveSize => '压缩包大小';

  @override
  String get archiveInfoUnpackedSize => '普通文件总大小';

  @override
  String get archiveInfoEntryCount => '归档条目数';

  @override
  String get archiveInfoFileCount => '普通文件条目数';

  @override
  String get archiveInfoFolderCount => '文件夹数（含隐式文件夹）';

  @override
  String get archiveInfoEncrypted => '包含加密条目';

  @override
  String get archiveInfoEditing => '归档编辑';

  @override
  String get archiveInfoEditable => '支持';

  @override
  String get archiveInfoReadOnly => '不可用';

  @override
  String get archiveInfoYes => '是';

  @override
  String get archiveInfoNo => '否';

  @override
  String get archiveInfoSnapshot =>
      '信息来自打开时读取的完整归档元数据，同名条目分别计数。读取元数据不代表文件完整性校验通过。';
}

/// The translations for Chinese, as used in China (`zh_CN`).
class AppLocalizationsZhCn extends AppLocalizationsZh {
  AppLocalizationsZhCn() : super('zh_CN');

  @override
  String get appTitle => '轻匣';

  @override
  String get home => '首页';

  @override
  String get openArchive => '打开压缩包';

  @override
  String get closeArchive => '关闭压缩包';

  @override
  String get homeTitle => '打开压缩包';

  @override
  String get homeBody => '浏览、解压文件，或创建新的压缩包。';

  @override
  String get archiveRoot => '压缩包根目录';

  @override
  String get up => '返回上级';

  @override
  String get name => '名称';

  @override
  String get size => '大小';

  @override
  String get type => '类型';

  @override
  String get modified => '修改时间';

  @override
  String get search => '搜索当前文件夹';

  @override
  String get empty => '此文件夹中没有项目';

  @override
  String get selectAll => '全选';

  @override
  String get cancel => '取消';

  @override
  String get folders => '文件夹';

  @override
  String get more => '下一页文件夹';

  @override
  String get previous => '上一页文件夹';

  @override
  String get language => '语言';

  @override
  String get theme => '主题';

  @override
  String get system => '跟随系统';

  @override
  String get light => '浅色';

  @override
  String get dark => '深色';

  @override
  String get errorTitle => '无法完成请求';

  @override
  String get details => '详情';

  @override
  String get retry => '重试';

  @override
  String get loading => '正在加载';

  @override
  String get file => '文件';

  @override
  String get folder => '文件夹';

  @override
  String get link => '链接';

  @override
  String get other => '其他';

  @override
  String get close => '关闭';

  @override
  String get selectionLimit => '选择区间过多，请使用连续选择或全选。';

  @override
  String status(int count, int selected) {
    return '$count 个项目 · 已选择 $selected 个';
  }

  @override
  String task(String operation, String state, int entries, int ms) {
    return '$operation · $state · $entries 个条目 · $ms 毫秒';
  }

  @override
  String operation(String value) {
    String _temp0 = intl.Intl.selectLogic(value, {
      'open': '打开压缩包',
      'query': '加载目录',
      'page': '加载文件',
      'folders': '加载文件夹',
      'selection': '选择文件',
      'extractAll': '解压全部',
      'extractSelected': '解压选中',
      'compress': '创建压缩包',
      'export': '准备文件',
      'probe': '识别文件类型',
      'directory': '加载本地目录',
      'directoryPage': '加载本地文件',
      'test': '测试压缩包',
      'delete': '删除归档条目',
      'rename': '重命名条目',
      'other': '文件任务',
    });
    return '$_temp0';
  }

  @override
  String taskState(String value) {
    String _temp0 = intl.Intl.selectLogic(value, {
      's1': '等待中',
      's2': '进行中',
      's3': '正在取消',
      's4': '已取消',
      's5': '已完成',
      's6': '失败',
      'other': '未知',
    });
    return '$_temp0';
  }

  @override
  String errorMessage(String value) {
    String _temp0 = intl.Intl.selectLogic(value, {
      'e1': '找不到文件。',
      'e2': '没有访问权限。',
      'e3': '不支持的压缩包格式。',
      'e4': '不支持的压缩方法。',
      'e5': '不支持此操作。',
      'e6': '压缩包无效。',
      'e7': '压缩包已损坏。',
      'e8': '密码错误。',
      'e9': '此压缩包需要密码。',
      'e10': '磁盘空间不足。',
      'e11': '输出已存在。',
      'e12': '操作已取消。',
      'e13': '清理失败。',
      'e14': '已达到资源上限。',
      'e15': '路径编码无效。',
      'e16': '压缩包路径不安全。',
      'e17': '发生输入输出错误。',
      'e18': '压缩包后端报告警告。',
      'e19': '压缩包后端报告错误。',
      'other': '请求失败，请查看详情。',
    });
    return '$_temp0';
  }

  @override
  String get components => '开源组件与许可';

  @override
  String get licenses => '许可证';

  @override
  String get unavailable => '不可用';

  @override
  String get modifiedBuild => '含未提交修改';

  @override
  String get createArchive => '新建压缩包';

  @override
  String get extractAll => '解压全部';

  @override
  String get extractSelected => '解压选中文件';

  @override
  String get extract => '解压';

  @override
  String get password => '密码';

  @override
  String get overwrite => '目标文件已存在时';

  @override
  String get applyToAll => '应用到所有冲突';

  @override
  String get conflictTitle => '目标文件已存在';

  @override
  String get staleAnswer => '此冲突已不再等待回答。';

  @override
  String get cleanupNotice => '操作未完成。解压会回滚新建输出，请检查目标目录及清理错误详情；已存在的文件可能已被替换。';

  @override
  String get addFiles => '添加文件';

  @override
  String get addFolder => '添加文件夹';

  @override
  String get clearInputs => '清空列表';

  @override
  String get inputLimit => '最多允许 4,096 个输入路径。';

  @override
  String inputCount(int count) {
    return '$count 个文件或文件夹';
  }

  @override
  String get formatMethod => '压缩格式 / 方法';

  @override
  String get level => '压缩级别';

  @override
  String get preservePermissions => '保留权限';

  @override
  String get preserveTimestamps => '保留修改时间';

  @override
  String get chooseOutput => '保存位置';

  @override
  String get replaceArchive => '创建成功后替换已有压缩包';

  @override
  String overwritePolicy(String value) {
    String _temp0 = intl.Intl.selectLogic(value, {
      'p0': '询问',
      'p1': '覆盖',
      'p2': '跳过',
      'p3': '重命名',
      'p4': '仅覆盖较旧文件',
      'other': '未知',
    });
    return '$_temp0';
  }

  @override
  String operationStats(String entries, String bytes, String speed, int ms) {
    return '$entries 个条目 · $bytes 字节 · $speed 字节/秒 · $ms 毫秒';
  }

  @override
  String compressionPhase(String value) {
    String _temp0 = intl.Intl.selectLogic(value, {
      'p1': '扫描输入',
      'p2': '写入归档',
      'p3': '完成输出',
      'other': '处理中',
    });
    return '$_temp0';
  }

  @override
  String get taskCenter => '任务中心';

  @override
  String get noTasks => '本次会话尚无任务。';

  @override
  String get clearHistory => '清空记录';

  @override
  String get recentArchives => '最近打开';

  @override
  String get removeRecent => '移除此记录';

  @override
  String get settingsProblem => '设置读取或保存失败，原数据已保留。请查看详情。';

  @override
  String get prepareDrag => '准备拖出';

  @override
  String get dragReady => '拖动文件到目标位置';

  @override
  String get exportCapacityReached =>
      '临时文件总容量已达到 2 GB。闲置文件会自动清理；请关闭外部程序中使用的文件，等待自动清理后重试。';

  @override
  String get exportFiles => '临时文件';

  @override
  String get exportRetention =>
      '临时文件共用 2 GB 总容量。外部打开或拖出的副本在最后一次使用后保留 10 分钟，随后自动清理；占用中的文件会继续重试。导航历史中的嵌套归档会保留。也可手动提前清理。';

  @override
  String get releaseExports => '使用完毕，清理文件';

  @override
  String get settings => '设置';

  @override
  String get back => '后退 (Alt+←)';

  @override
  String get forward => '前进 (Alt+→)';

  @override
  String get menuFile => '文件';

  @override
  String get menuCommands => '命令';

  @override
  String get menuTools => '工具';

  @override
  String get menuFavorites => '收藏夹';

  @override
  String get menuHelp => '帮助';

  @override
  String get notImplemented => '尚未实现';

  @override
  String get noRecentArchives => '暂无最近记录';

  @override
  String get testArchive => '测试';

  @override
  String get viewFile => '查看';

  @override
  String get deleteEntries => '删除';

  @override
  String get findFiles => '查找';

  @override
  String get wizard => '向导';

  @override
  String get information => '信息';

  @override
  String get repairArchive => '修复';

  @override
  String get convertArchive => '转换压缩包';

  @override
  String get renameEntry => '重命名';

  @override
  String get addFavorite => '添加到收藏夹';

  @override
  String get organizeFavorites => '整理收藏夹';

  @override
  String get fileAssociations => '文件关联';

  @override
  String get helpContents => '帮助主题';

  @override
  String get dragOut => '拖出';

  @override
  String get ready => '就绪';

  @override
  String get thisPC => '此电脑';

  @override
  String get browseLocal => '浏览本地文件';

  @override
  String get openFolder => '打开文件夹';

  @override
  String get location => '输入文件夹或压缩包路径';

  @override
  String get refresh => '刷新 (F5)';

  @override
  String get deleteUnavailable => '请选择可写的非加密 ZIP、7z 或 TAR 归档中的条目；临时嵌套归档不支持删除。';

  @override
  String deleteConfirmation(int count) {
    return '删除选中的 $count 项及所选文件夹的全部内容？此操作将重写压缩包，完成后无法撤销。';
  }

  @override
  String get renameNewName => '新名称';

  @override
  String get renameHint => '此操作将重写压缩包。重命名文件夹会同时更新其中所有条目的路径。';

  @override
  String get renameInvalidName => '请输入单个名称，不得含路径分隔符、控制字符，也不能为“.”或“..”。';

  @override
  String get archiveInfoTitle => '压缩包信息';

  @override
  String get archiveInfoPath => '压缩包路径';

  @override
  String get archiveInfoFormat => '检测到的格式';

  @override
  String get archiveInfoArchiveSize => '压缩包大小';

  @override
  String get archiveInfoUnpackedSize => '普通文件总大小';

  @override
  String get archiveInfoEntryCount => '归档条目数';

  @override
  String get archiveInfoFileCount => '普通文件条目数';

  @override
  String get archiveInfoFolderCount => '文件夹数（含隐式文件夹）';

  @override
  String get archiveInfoEncrypted => '包含加密条目';

  @override
  String get archiveInfoEditing => '归档编辑';

  @override
  String get archiveInfoEditable => '支持';

  @override
  String get archiveInfoReadOnly => '不可用';

  @override
  String get archiveInfoYes => '是';

  @override
  String get archiveInfoNo => '否';

  @override
  String get archiveInfoSnapshot =>
      '信息来自打开时读取的完整归档元数据，同名条目分别计数。读取元数据不代表文件完整性校验通过。';
}
