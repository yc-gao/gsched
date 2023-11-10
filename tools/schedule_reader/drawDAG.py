# 导入模块
import numpy as np
import networkx as nx
import matplotlib.pyplot as plt
import argparse

parser = argparse.ArgumentParser(description='PyEngine Arg Parser')
parser.add_argument(
    '--adj_matrix',
    type=str,
    default=None,
    help='specify the adj-matrix for testing')
parser.add_argument(
    '--node_label',
    type=str,
    default=None,
    help='specify the node-label path for testing')
parser.add_argument(
    '--n',
    type=int,
    default=None,
    help='specify the node-label path for testing')

args = parser.parse_args()

n = args.n
adj_matrix = np.fromfile(args.adj_matrix, dtype=np.int32)
adj_matrix = np.array(adj_matrix)
adj_matrix = np.reshape(adj_matrix, (n, n))
print(adj_matrix)

# 根据邻接矩阵创建一个有向图对象
G = nx.from_numpy_array(adj_matrix, create_using=nx.DiGraph)

# 给每个节点添加标签，从A到E

labels = {0 : "top_planningNode_pass_0",
1 : "process8_ssm_pass_0",
2 : "top_planningNode_pass_2",
3 : "top_planningNode_pass_1",
4 : "top_controlNode_pass_0",
5 : "top_controlNode_pass_1",
6 : "process7_ssm_pass_0",
7 : "top_controlNode_pass_2",
8 : "top_output50Node_pass_0",
9 : "process6_ssm_pass_0",
10 : "top_output50Node_pass_2",
11 : "top_output50Node_pass_1",
12 : "top_map_engineNode_pass_0",
13 : "process9_ssm_pass_0",
14 : "top_map_engineNode_pass_2",
15 : "top_map_engineNode_pass_1",
16 : "top_perceptionNode_pass_2",
17 : "top_perceptionNode_pass_1_submittee",
18 : "top_perceptionNode_pass_3",
19 : "process1_ssm_pass_0",
20 : "top_perceptionNode_pass_0",
21 : "top_perceptionNode_pass_2_submittee",
22 : "top_perceptionNode_pass_1",
23 : "top_input10Node_pass_0",
24 : "top_input10Node_pass_2",
25 : "top_input10Node_pass_1",
26 : "process0_ssm_pass_0",
27 : "top_percep_aebNode_pass_2",
28 : "top_percep_aebNode_pass_0",
29 : "process2_ssm_pass_0",
30 : "top_percep_aebNode_pass_1",
31 : "top_output10Node_pass_0",
32 : "process3_ssm_pass_0",
33 : "top_output10Node_pass_2",
34 : "top_output10Node_pass_1",
35 : "top_input50Node_pass_0",
36 : "process4_ssm_pass_0",
37 : "top_input50Node_pass_2",
38 : "top_input50Node_pass_1",
39 : "top_aebNode_pass_0",
40 : "process5_ssm_pass_0",
41 : "top_aebNode_pass_2",
42 : "top_aebNode_pass_1",}
nx.set_node_attributes(G, labels, 'label')

# 给每条边添加权值属性
edge_labels = nx.get_edge_attributes(G, 'weight')

# 绘制有向网络节点图，使用spring布局算法
pos = nx.kamada_kawai_layout(G)
nx.draw(G, pos, with_labels=True, labels=labels)
# nx.draw_networkx_edge_labels(G, pos, edge_labels=edge_labels)

# 显示图像
plt.show()
