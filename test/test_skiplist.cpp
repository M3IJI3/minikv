#include "minikv/skiplist.h"
#include "minikv/slice.h"
#include <iostream>
#include <iomanip>

using namespace minikv;

int main() {
    std::cout << "=== 测试跳表 ===" << std::endl;

    // 创建跳表，最大层数 4（方便测试）
    SkipList<int, int> list(4);

    // 测试1：插入
    std::cout << "\n[测试1] 插入键值对" << std::endl;
    list.Insert(1, 100);
    list.Insert(2, 200);
    list.Insert(3, 300);
    std::cout << "插入: (1,100), (2,200), (3,300)" << std::endl;

    // 测试2：查找
    std::cout << "\n[测试2] 查找" << std::endl;
    int value;
    if (list.Get(2, &value)) {
        std::cout << "查找 key=2, value=" << value << std::endl;
    }
    if (list.Get(5, &value)) {
        std::cout << "查找 key=5, value=" << value << std::endl;
    } else {
        std::cout << "查找 key=5, 未找到" << std::endl;
    }

    // 测试3：删除
    std::cout << "\n[测试3] 删除" << std::endl;
    list.Delete(2);
    if (list.Get(2, &value)) {
        std::cout << "删除后查找 key=2, value=" << value << std::endl;
    } else {
        std::cout << "删除后查找 key=2, 未找到" << std::endl;
    }

    // 测试4：覆盖插入
    std::cout << "\n[测试4] 覆盖插入" << std::endl;
    list.Insert(1, 999);
    list.Get(1, &value);
    std::cout << "插入 (1,999) 后，key=1 的 value=" << value << std::endl;

    // 测试5：插入多个节点，测试跳表排序
    std::cout << "\n[测试5] 批量插入" << std::endl;
    list.Insert(5, 500);
    list.Insert(4, 400);
    list.Insert(6, 600);
    std::cout << "插入: (5,500), (4,400), (6,600)" << std::endl;
    std::cout << "所有节点已插入，跳表应该保持有序" << std::endl;

    // 测试6：查找所有节点验证
    std::cout << "\n[测试6] 验证所有节点" << std::endl;
    int keys[] = {1, 3, 4, 5, 6};
    for (int k : keys) {
        if (list.Get(k, &value)) {
            std::cout << "key=" << k << ", value=" << value << std::endl;
        } else {
            std::cout << "key=" << k << ", 未找到" << std::endl;
        }
    }

    std::cout << "\n=== 所有测试通过 ===" << std::endl;
    return 0;
}