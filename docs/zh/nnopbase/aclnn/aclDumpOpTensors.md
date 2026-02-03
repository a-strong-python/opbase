# aclDumpOpTensors<a name="ZH-CN_TOPIC_0000001983530440"></a>

## 功能说明<a name="section36583473819"></a>

算子自定义Dump算子输入/输出数据。算子开发者在算子实现过程中调用本接口触发Dump算子输入/输出数据，用于算子精度对比。本接口需要在使能Data Dump功能时有效。

## 函数原型<a name="section13230182415108"></a>

```
aclnnStatus aclDumpOpTensors(const char *opType, const char *opName, const aclTensor *tensors, size_t inputTensorNum, size_t outputTensorNum, aclrtStream stream)
```

## 参数说明<a name="section75395119104"></a>

<a name="zh-cn_topic_0122830089_table438764393513"></a>
<table><thead align="left"><tr id="zh-cn_topic_0122830089_row53871743113510"><th class="cellrowborder" valign="top" width="23.82%" id="mcps1.1.4.1.1"><p id="zh-cn_topic_0122830089_p1438834363520"><a name="zh-cn_topic_0122830089_p1438834363520"></a><a name="zh-cn_topic_0122830089_p1438834363520"></a>参数名</p>
</th>
<th class="cellrowborder" valign="top" width="23.59%" id="mcps1.1.4.1.2"><p id="p1769255516412"><a name="p1769255516412"></a><a name="p1769255516412"></a>输入/输出</p>
</th>
<th class="cellrowborder" valign="top" width="52.59%" id="mcps1.1.4.1.3"><p id="zh-cn_topic_0122830089_p173881843143514"><a name="zh-cn_topic_0122830089_p173881843143514"></a><a name="zh-cn_topic_0122830089_p173881843143514"></a>说明</p>
</th>
</tr>
</thead>
<tbody><tr id="zh-cn_topic_0122830089_row2038874343514"><td class="cellrowborder" valign="top" width="23.82%" headers="mcps1.1.4.1.1 "><p id="p14938343556"><a name="p14938343556"></a><a name="p14938343556"></a>opType</p>
</td>
<td class="cellrowborder" valign="top" width="23.59%" headers="mcps1.1.4.1.2 "><p id="p13937204313518"><a name="p13937204313518"></a><a name="p13937204313518"></a>输入</p>
</td>
<td class="cellrowborder" valign="top" width="52.59%" headers="mcps1.1.4.1.3 "><p id="p6936124317513"><a name="p6936124317513"></a><a name="p6936124317513"></a>算子类型。</p>
</td>
</tr>
</tbody>
<tbody><tr id="zh-cn_topic_0122830089_row2038874343514"><td class="cellrowborder" valign="top" width="23.82%" headers="mcps1.1.4.1.1 "><p id="p14938343556"><a name="p14938343556"></a><a name="p14938343556"></a>opName</p>
</td>
<td class="cellrowborder" valign="top" width="23.59%" headers="mcps1.1.4.1.2 "><p id="p13937204313518"><a name="p13937204313518"></a><a name="p13937204313518"></a>输入</p>
</td>
<td class="cellrowborder" valign="top" width="52.59%" headers="mcps1.1.4.1.3 "><p id="p6936124317513"><a name="p6936124317513"></a><a name="p6936124317513"></a>算子名称。</p>
</td>
</tr>
</tbody>
<tbody><tr id="zh-cn_topic_0122830089_row2038874343514"><td class="cellrowborder" valign="top" width="23.82%" headers="mcps1.1.4.1.1 "><p id="p14938343556"><a name="p14938343556"></a><a name="p14938343556"></a>tensors</p>
</td>
<td class="cellrowborder" valign="top" width="23.59%" headers="mcps1.1.4.1.2 "><p id="p13937204313518"><a name="p13937204313518"></a><a name="p13937204313518"></a>输入</p>
</td>
<td class="cellrowborder" valign="top" width="52.59%" headers="mcps1.1.4.1.3 "><p id="p6936124317513"><a name="p6936124317513"></a><a name="p6936124317513"></a>aclTensor数组（输入算子在前，输出算子在后）。</p>
</td>
</tr>
</tbody>
<tbody><tr id="zh-cn_topic_0122830089_row2038874343514"><td class="cellrowborder" valign="top" width="23.82%" headers="mcps1.1.4.1.1 "><p id="p14938343556"><a name="p14938343556"></a><a name="p14938343556"></a>inputTensorNum</p>
</td>
<td class="cellrowborder" valign="top" width="23.59%" headers="mcps1.1.4.1.2 "><p id="p13937204313518"><a name="p13937204313518"></a><a name="p13937204313518"></a>输入</p>
</td>
<td class="cellrowborder" valign="top" width="52.59%" headers="mcps1.1.4.1.3 "><p id="p6936124317513"><a name="p6936124317513"></a><a name="p6936124317513"></a>aclTensor数组中的输入算子个数。</p>
</td>
</tr>
</tbody>
<tbody><tr id="zh-cn_topic_0122830089_row2038874343514"><td class="cellrowborder" valign="top" width="23.82%" headers="mcps1.1.4.1.1 "><p id="p14938343556"><a name="p14938343556"></a><a name="p14938343556"></a>outputTensorNum</p>
</td>
<td class="cellrowborder" valign="top" width="23.59%" headers="mcps1.1.4.1.2 "><p id="p13937204313518"><a name="p13937204313518"></a><a name="p13937204313518"></a>输入</p>
</td>
<td class="cellrowborder" valign="top" width="52.59%" headers="mcps1.1.4.1.3 "><p id="p6936124317513"><a name="p6936124317513"></a><a name="p6936124317513"></a>aclTensor数组中的输出算子个数。</p>
</td>
</tr>
</tbody>
<tbody><tr id="zh-cn_topic_0122830089_row2038874343514"><td class="cellrowborder" valign="top" width="23.82%" headers="mcps1.1.4.1.1 "><p id="p14938343556"><a name="p14938343556"></a><a name="p14938343556"></a>stream</p>
</td>
<td class="cellrowborder" valign="top" width="23.59%" headers="mcps1.1.4.1.2 "><p id="p13937204313518"><a name="p13937204313518"></a><a name="p13937204313518"></a>输入</p>
</td>
<td class="cellrowborder" valign="top" width="52.59%" headers="mcps1.1.4.1.3 "><p id="p6936124317513"><a name="p6936124317513"></a><a name="p6936124317513"></a>Stream指针。</p>
</td>
</tr>
</tbody>
</table>

## 返回值说明<a name="section25791320141317"></a>

返回0表示成功，返回其他值表示失败，返回码列表参见[公共接口返回码](公共接口返回码.md)。

## 约束说明<a name="section141811212135015"></a>

无

## 调用示例<a name="section1655912368315"></a>

接口调用请参考[aclCreateTensor](aclCreateTensor.md)的调用示例。
关键代码示例如下（仅供参考，不支持直接拷贝运行）。
```
// 将at::Tensor转换为aclTensor
#define ACL_TENSOR(x) aclTensor{x.sizes().data(), x.sizes().size(), convertDataType(x), x.strides().data(), x.storage_offset(), convertFormat(x), convertStorageDims(x.storage()), convertStorageDimsNum(x.storage()), x.storage().data}
// 创建aclTensor数组
#define INIT_ACL_TENSOR_ARRAY(tensors, ...) struct aclTensor tensors[] = {__VA_ARGS__}


namespace my_add {
at::Tensor run_add_cunstom(const at::Tensor& x, const at::Tensor& y)
{
    auto aclStream = c10_npu::getCurrentNPUStream().stream(false);
    at::Tensor z = at::empty_like(x);
    uint32_t blockDim = 8;
    uint32_t totalLength = 1;
    for (uint32_t size : x.sizes()) {
        totalLength *= size;
    }
    add_custom<<<blockDim, nullptr, aclStream>>>((uint8_t*)(x.mutable_data_ptr()), (uint8_t*)(y.mutable_data_ptr()), (uint8_t*)(z.mutable_data_ptr()), totalLength);
    INIT_ACL_TENSOR_ARRAY(tensors, ACL_TENSOR(x), ACL_TENSOR(y), ACL_TENSOR(z));
    aclDumpOpTensors("Add", "add_custom", tensors, 2, 1, aclStream);
    return z;
}
} // namespace my_add
```
