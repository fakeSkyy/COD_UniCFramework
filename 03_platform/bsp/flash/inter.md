# Flash 接口说明

提供一个非易失存储区域的读写、擦除及几何查询，所有地址均为区域内相对偏移。
公开头文件：[plat_flash.h](plat_flash.h)。

## 构建

- `Flash_Instance_s` 绑定区域 ops 和后端 ctx。
- `PLAT_Flash_Init(inst, ops, ctx)` 初始化调用方存储，返回 bool。
- `PLAT_Flash_Create(ops, ctx)` 分配实例，失败 NULL。
- 构建仅向定义 `PLAT_ALLOW_CONSTRUCTION` 的组合根开放；无公开 Destroy 接口。
- 实例、ops、ctx 在所有访问完成前必须有效；优先使用静态实例。

## 访问与几何

- `PLAT_Flash_Read(f, off, dst, len)` 读取非零字节数，成功 true，参数或范围错误 false。
- `PLAT_Flash_Write(f, off, src, len)` 编程并回读校验；true 表示写入和校验均成功。
- `PLAT_Flash_EraseSector(f, off)` 擦除包含 off 的整个扇区并验证为空白，返回 bool。
- `PLAT_Flash_IsErased(f, off, len)` 检查非零长度范围是否全为 `0xFF`。
- `PLAT_Flash_Size(f)` 返回区域总字节数。
- `PLAT_Flash_SectorOf(f, off)` 返回所在扇区索引。
- `PLAT_Flash_SectorBase(f, off)` 返回该扇区起始相对字节偏移。
- `PLAT_Flash_SectorSize(f, off)` 返回该扇区字节数，不应假设各扇区等大。
- `PLAT_Flash_WriteGranularity(f)` 返回最小编程单元字节数，通常为 2 的幂。
- 几何接口参数无效时返回 0；扇区索引和起始偏移的 0 也可能合法，需另行校验范围。

## 写入与并发约束

- 写入前必须擦除；off 和 len 必须是编程粒度整数倍，不能依赖重写来修改已有位。
- 擦除会破坏同扇区其他对象；先用扇区查询检查布局。
- 内部 Flash 擦除可能停顿 CPU 和中断达秒级，只能在启动或明确维护状态执行，不能在电机使能时执行。
- 平台不提供事务或互斥，调用方协调同一区域的读写与擦除。
