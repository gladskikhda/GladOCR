# Table recognition — the results

The share of the expected cell texts each model carried, per table.
The cells were read by hand from the crops; the models saw the crop and the
table prompt of the app. Every model ran on the CPU, one crop at a time.

| Model | thermo-functions | phase-equilibrium | boundary-layers | thermodynamic-values | indices | dimensionless-numbers | reaction-values | physical-constants | mean |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Granite Vision 5.0 4B, Q4_K_M | 88% | 93% | 69% | 100% | 90% | 88% | 92% | 87% | 88% |
| PaddleOCR-VL-1.8, bf16 | 94% | 93% | 94% | 100% | 100% | 84% | 92% | 100% | 95% |
| MinerU2.5-Pro, Q8_0 (the project's own conversion) | 94% | 87% | 94% | 92% | 100% | 92% | 100% | 93% | 94% |
| MinerU2.5-Pro, Q8_0 (the community packaging) | 94% | 87% | 94% | 92% | 100% | 92% | 100% | 93% | 94% |
| GLM-OCR, Q8_0 | 75% | 80% | 75% | 83% | 90% | 84% | 69% | 73% | 79% |

## Granite Vision 5.0 4B, Q4_K_M

The prompt: `<tables_html>`

### thermo-functions — 88%

Missing: Продолжение табл 5.1, Соотношение взаимности

```
[<html><table><tbody><tr><td>Функция</td><td>Символ</td><td>Определение</td><td>Дифференциальное уравнение</td><td>Функциональная зависимость</td></tr><tr><td>Внутренняя энергия</td><td>U</td><td>--</td><td>TdS-pdV=dU</td><td>U=f(S,V)</td></tr><tr><td>Энтальпия</td><td>H</td><td>U+pV</td><td>TdS+Vdp=dH</td><td>H=f(S,p)</td></tr><tr><td>Свободная энергия</td><td>F</td><td>U-TS</td><td>-(pdV+SdT)=dF</td><td>F=f(V,T)</td></tr><tr><td>Термодина-мический по-тенциал</td><td>Φ</td><td>U-TS+pV</td><td>Vdp-SdT=dΦ</td><td>Φ=f(p,T)</td></tr></tbody></table></html>,<html><table><tbody><tr><td>Функция</td><td>Уравнение в частных производных</td><td>Значения частных произ-водных</td><td>Соотношения вза-имности (уравнения Максвелла)</td></tr><tr><td>Внутренняя энергия</td><td>dU = (∂U/∂S)νdS + +(∂U/∂V)sdV</td><td>(∂U/∂S)ν = T; (∂U/∂V)s = -p</td><td>(∂T/∂V)s = -(∂p/∂S)ν</td></tr><tr><td>Энтальпия</td><td>dH = (∂H/∂S)p dS + +(∂H/∂p)sdp</td><td>(∂H/∂S)p = T; (∂H/∂S)s = V</td><td>(∂T/∂p)s = -(∂V/∂S)p</td></tr><tr><td>Свободная энергия</td><td>dF = (∂F/∂V)TdV + +(∂F/∂T)vdT</td><td>(∂F/∂V)T = -p; (∂F/∂T)v = -S</td><td>(∂p/∂T)v = -(∂S/∂V)T</td></tr><tr><td>Термодина-мический по-тенциал</td><td>dΦ = (∂Φ/∂p)Tdp + +(∂Φ/∂T)pdT</td><td>(∂Φ/∂T)T = V; (∂Φ/∂T)p = -S</td><td>(∂V/∂T)p = -(∂S/∂T)p</td></tr></tbody></table></html>]
```

### phase-equilibrium — 93%

Missing: Молярная доля пара, Топливно-воздушная смесь

```
[<html><table><tbody><tr><td>Компонент</td><td>Число киломо- лей в исходной смеси N10</td><td>Молярная доля в жид- кой фазе x10</td><td>K173°</td><td>Ki/K173°</td><td>Ki</td><td>Молярная доля паря (ΔNj/NE0), iπ, μ, i</td><td>Число ки- ломолей паров ΔNl</td><td>n1 = ΔN1/ΔNE + N0</td><td>x1 = n1/K1</td><td>p1 = p · n1 p1, 6ап</td></tr><tr><td>н-Гептан C7H16</td><td>1,53</td><td>0,3</td><td></td><td>15</td><td>0,018</td><td>0,1515</td><td>0,776</td><td>3,59·10-3</td><td>0,2</td><td>0,0359</td></tr><tr><td>н-Октан C8H18</td><td>1,5</td><td>0,29</td><td>0,0012</td><td>5,8</td><td>0,007</td><td>0,0852</td><td>0,436</td><td>2,02·10-3</td><td>0,29</td><td>0,0202</td></tr><tr><td>н-Декан C10H22</td><td>2,09</td><td>0,41</td><td></td><td>1</td><td>0,0012</td><td>0,0255</td><td>0,1306</td><td>6,05·10-4</td><td>0,51</td><td>0,0061</td></tr><tr><td>Воздух</td><td>Ns=214,53</td><td>-</td><td></td><td>-</td><td>-</td><td>-</td><td>-</td><td>0,994</td><td>-</td><td>10</td></tr><tr><td>Топливная смесь</td><td>NE0=5,12</td><td>1,0</td><td></td><td>-</td><td>-</td><td>0,262</td><td>ΔNE=1,343</td><td>-</td><td>1,0</td><td>-</td></tr><tr><td>Топливо- воздушная смесь</td><td>Ns+NE0= =219,65</td><td>-</td><td></td><td>-</td><td>-</td><td>-</td><td>Ns+ΔNE= =215,87</td><td>1,0002</td><td>-</td><td>10,06</td></tr></tbody></table></html>]
```

### boundary-layers — 69%

Missing: Вязкий подслой, Турбулентная вязкость, Длина пути перемешивания, Турбулентное число Прандтля, Зависит от скорости

```
[<html><table><tbody><tr><td rowspan="2">Параметры пограничного слоя</td><td colspan="2">Внутренний пристенный слой</td><td rowspan="2">Область логарифмического закона (закона стенки)</td><td rowspan="2">Внешний слой Закон следа</td></tr><tr><td>Вязкий подслоё</td><td>Переходный слой</td></tr><tr><td>Область внутри пограничного слоя (приближенно)</td><td>0<y+<5 0<yδ<0,002</td><td>5<y+<60 0,002<yδ<0,02</td><td>60<y+<300 0,02<yδ<0,1</td><td>300<y+<3000 0,1<yδ<1</td></tr><tr><td>Распределение скорости</td><td>u/ut=u+</td><td>u/ut=11 arctg y+11(Bq=0; k+=0)</td><td>u/ut=1 ln y+ +utC(Bq, k)+</td><td>ue−ut=uτ2,5 ln(yδ)+utC(Bq)[−[2−w(yδ)]k]</td></tr><tr><td>Turbulentная вяз-кость vt</td><td></td><td>vt=kuτy</td><td></td><td>vt=α1utδ0,06≤α1≤0,075</td></tr><tr><td>Длина пути перемещения l</td><td></td><td>l=kyD</td><td></td><td>l≈0,098</td></tr><tr><td>Turbulentное число Прандтля Prt (Prt>0,6)</td><td></td><td>0,90<Prt<1,02</td><td></td><td>Prt=0,95−0,45(yδ)2</td></tr><tr><td>Распределение температуры T̄</td><td>T̄=Tw(1−BqPrtwy+)</td><td></td><td>T̄=Tw−kqwykερtw2ku2</td><td></td></tr><tr><td>Примечания</td><td>Zависит от скорости; не зависит от градиента давления</td><td></td><td>Градиент скорости не зависит от ν</td><td>Zависит от градиента давления через параметр Π</td></tr></tbody></table></html>]
```

### thermodynamic-values — 100%

```
[<html><table><tbody><tr><td>Величина</td><td>Обозначение ¹</td><td>Единицы физических величин</td></tr><tr><td>Энтальпия (удельная)Внутренняя энергия (удельная)Функция Гиббса, или свободная энтальпия (удельная)Свободная энергия (удельная)Энергия (удельная)Химический потенциалУдельная теплоемкостьТемператураСреднелогарифмическая разность температур</td><td>huig=g=h−Ts f=u−Ts sμcP, cV TΔTLM</td><td>Дж/кгДж/кгДж/кгДж/кгДж/(кг·К)Дж/кгДж/(кг·К)К, °CК, °C</td></tr></tbody></table></html>]
```

### indices — 90%

Missing: Обозначение

```
[<html><table><tbody><tr><td>Величина</td><td>Обозначе-</td><td>Величина</td><td>Обозначе-</td></tr><tr><td>Стенка</td><td>w</td><td>Жидкость</td><td>l</td></tr><tr><td>Объем</td><td>b</td><td>Газовая фаза</td><td>g</td></tr><tr><td>Среднее значение</td><td>m</td><td>Вход</td><td>in</td></tr><tr><td>Твердая фаза</td><td>s</td><td>Выход</td><td>out</td></tr></tbody></table></html>]
```

### dimensionless-numbers — 88%

Missing: Число Гретха, Число Стэнтона, Число Струхаля

```
[<html><table><tbody><tr><td>Наименование</td><td>Обозначение и определение</td></tr><tr><td>Число Архимеда</td><td>Ar=gI3Δρ/(v2ρ)=gl3ρΔρ/η2</td></tr><tr><td>Число Био</td><td>Bi=αgI/λs или αlI/λs</td></tr><tr><td>Эффективность</td><td>E</td></tr><tr><td>Число Эйлера</td><td>Eu=Δp/(ρu2/2)</td></tr><tr><td>Число Фурье</td><td>Fo=kt/l2=λt(ρcpl2)</td></tr><tr><td>Число Фруда</td><td>Fr=μ2/gl</td></tr><tr><td>Число Галилея</td><td>Ga=l3g/g/v2=l3gρ2/η2</td></tr><tr><td>Число Грасгофа</td><td>Gr=gI3Δρ/(v2ρ)=gl3ρΔρ/η2</td></tr><tr><td>Число Гретца</td><td>Gz=ud2/(kl)=ud2ρcp/(λl)=RePrd/l</td></tr><tr><td>Число Кнудсена</td><td>Kp=l0/l, где l0—длина свободно-пробега молекул</td></tr><tr><td>Число Льюиса</td><td>Le=k/δ=λ/(ρcpδ)</td></tr><tr><td>Число Маха</td><td>Ma=μ/uзвука</td></tr><tr><td>Число единиц переноса</td><td>NTU</td></tr><tr><td>Число Нуссельта</td><td>Nu=αl/λ</td></tr><tr><td>Число Пекле</td><td>Pe=ul/k=ulρcp/λ=RePr</td></tr><tr><td>Число фазового перехода1</td><td>Ph=cpΔT/Δhgl</td></tr><tr><td>Число Прандтля</td><td>Pr=ν/k=ηcp/λ</td></tr><tr><td>Число Релея</td><td>Ra=CrPr</td></tr><tr><td>Число Рейнольдса</td><td>Re=ul/ν=ulρ/η=ml/η</td></tr><tr><td>Число Шмидта</td><td>Sc=ν/δ=ηρ/δ</td></tr><tr><td>Число Шервуда</td><td>Sh=βl/δ</td></tr><tr><td>Число Стентоия</td><td>St=α/(ρucp)=Nu/(RePr)</td></tr><tr><td>Число Струхала</td><td>Sr=fl/u</td></tr><tr><td>Число Вебера</td><td>We=u2ρl/σ</td></tr></tbody></table></html>]
```

### reaction-values — 92%

Missing: Единицы физических величин

```
[<html><table><tbody><tr><td>Величина</td><td>Обозначение</td><td>Единницы физических величин</td></tr><tr><td>Энтальпия реакции, энталь- пия фазового перехода, скры- тая теплота</td><td>Δh</td><td>Дж/кг</td></tr><tr><td>Энергия активации</td><td>ΔE</td><td>Дж/кг</td></tr><tr><td>Константа равновесия</td><td>K</td><td>Различные</td></tr><tr><td>Константа скорости реакции</td><td>k</td><td>Различные</td></tr><tr><td>Скорость реакции</td><td>r</td><td>моль/(м3·с)</td></tr><tr><td>Коэффициент активности</td><td>γl</td><td>—</td></tr><tr><td>Коэффициент летучести</td><td>γg</td><td>—</td></tr><tr><td>Стехиометрические коэффи- циенты</td><td>vi</td><td>—</td></tr></tbody></table></html>]
```

### physical-constants — 87%

Missing: Обозначение, Универсальная газовая постоянная

```
[<html><table><tbody><tr><td>Величина</td><td>Обозна­ чение</td><td>Единицы физических величин</td></tr><tr><td>Универсальная газо­ вая постоянная</td><td>ℛ</td><td>8,314 Дж/(моль·К)</td></tr><tr><td>Число Лошмидта</td><td>ℒ</td><td>2,6872·1019 см−3</td></tr><tr><td>Число Авогадро</td><td>ℒ</td><td>6,0252·1023 1/моль</td></tr><tr><td>Постоянная Стефана— Больцмана</td><td>Cs</td><td>5,6697·10−8 Вт/(м2·К4)</td></tr><tr><td>Ускорение силы тя­ жести</td><td>g</td><td>м/c2</td></tr><tr><td>Стандартное ускорение силы тяжести</td><td>gn</td><td>9,8 м/c2</td></tr></tbody></table></html>]
```

## PaddleOCR-VL-1.8, bf16

The prompt: `Table Recognition:`

### thermo-functions — 94%

Missing: Соотношение взаимности

```
<fcel>Функция<fcel>Символ<fcel>Определение<fcel>Дифференциальное уравнение<fcel>Функциональная зависимость<nl><fcel>Внутренняя энергия<fcel>U<fcel>-<fcel>TdS-pdV=dU<fcel>U=f(S,V)<nl><fcel>Энтальпия<fcel>H<fcel>U+pV<fcel>TdS+Vdp=dH<fcel>H=f(S,p)<nl><fcel>Свободная энергия<fcel>F<fcel>U-TS<fcel>-(pdV+SdT)=dF<fcel>F=f(V,T)<nl><fcel>Термодина-мический по-тенциал<fcel>Ф<fcel>U-TS+pV<fcel>Vdp-SdT=dΦ<fcel>Φ=f(p,T)<nl><fcel>Продолжение табл 5.1<lcel><lcel><lcel><lcel><nl><fcel>Функция<fcel>Уравнение в частных производных<lcel><fcel>Значения частных производных<fcel>Соотношения вза-имности (уравнения Максвелла)<nl><fcel>Внутренняя энергия<fcel>dU = (∂U/∂S)v dS + (∂U/∂V)s dV<lcel><fcel>(∂U/∂S)v = T; (∂U/∂V)s = -p<fcel>(∂T/∂V)s = -(∂p/∂S)v<nl><fcel>Энтальпия<fcel>dH = (∂H/∂S)p dS + (∂H/∂p)s dp<lcel><fcel>(∂H/∂S)p = T; (∂H/∂p)s = V<fcel>(∂T/∂p)s = -(∂V/∂S)p<nl><fcel>Свободная энергия<fcel>dF = (∂F/∂V)T dV + (∂F/∂T)v dT<lcel><fcel>(∂F/∂V)T = -p; (∂F/∂T)v = -S<fcel>(∂p/∂T)v = -(∂S/∂V)T<nl><fcel>Термодина-мический по-тенциал<fcel>dΦ = (∂Φ/∂p)T dp + (∂Φ/∂T)p dT<lcel><fcel>(∂Φ/∂p)T = V; (∂Φ/∂T)p = -S<fcel>(∂V/∂T)p = -(∂S/∂p)T<nl>
```

### phase-equilibrium — 93%

Missing: Число киломолей в исходной смеси, Топливно-воздушная смесь

```
<fcel>Компонент<fcel>Число киломол-лей в исходной смеси  $N_{i0}$<fcel>Молярная доля в жид-кой фазе  $x_{i0}$<fcel> $K_{173}^{\circ}$<fcel> $K_{i}/K_{173}^{\circ}$<fcel> $K_{i}$<fcel>Молярная доля пара ( $\Delta N_{i}/N_{20}$),  $i_{n}, \mu, i$<fcel> $i_{n}, \mu=0,262$<lcel><lcel><lcel><nl><ucel><ucel><ucel><ucel><ucel><ucel><ucel><fcel>Число ки-ломолей паров  $\Delta N_{i}$<fcel> $n_{i}=\frac{\Delta N_{i}}{\Delta N_{E}+N_{e}}$<fcel> $x_{i}=\frac{n_{i}}{K_{i}}$<fcel> $p_{i}=p \cdot n_{i}$  $p_{i}$, бар<nl><fcel>н-Гептан  $C_{7}H_{16}$<fcel>1,53<fcel>0,3<fcel>0,0012<fcel>15<fcel>0,018<fcel>0,1515<fcel>0,776<fcel> $3,59 \cdot 10^{-3}$<fcel>0,2<fcel>0,0359<nl><fcel>н-Октан  $C_{8}H_{18}$<fcel>1,5<fcel>0,29<ucel><fcel>5,8<fcel>0,007<fcel>0,0852<fcel>0,436<fcel> $2,02 \cdot 10^{-3}$<fcel>0,29<fcel>0,0202<nl><fcel>н-Декан  $C_{10}H_{22}$<fcel>2,09<fcel>0,41<ucel><fcel>1<fcel>0,0012<fcel>0,0255<fcel>0,1306<fcel> $6,05 \cdot 10^{-4}$<fcel>0,51<fcel>0,0061<nl><fcel>Воздух<fcel> $N_{b}=214,53$<fcel>-<ecel><fcel>-<fcel>-<fcel>-<fcel>-<fcel>0,994<fcel>-<fcel>10<nl><fcel>Топливная смесь<fcel> $N_{20}=5,12$<fcel>1,0<ecel><fcel>-<fcel>-<fcel>0,262<fcel> $\Delta N_{2}=1,343$<fcel>-<fcel>1,0<fcel>-<nl><fcel>Топливо-воздушная смесь<fcel> $N_{b}+N_{20}==219,65$<fcel>-<ecel><fcel>-<fcel>-<fcel>-<fcel> $N_{b}+\Delta N_{2}==215,87$<fcel>1,0002<fcel>-<fcel>10,06<nl>
```

### boundary-layers — 94%

Missing: Длина пути перемешивания

```
<fcel>Параметры пограничного слоя<fcel>Внутренний пристенный слой<lcel><fcel>Область логарифмне-ского закона (закона стенки)<fcel>Внешний слой<nl><ucel><fcel>Вязкий подслой<fcel>Переходный слой<ucel><fcel>Закон следа<nl><fcel>Область внутри пограничного слоя (приближенно)<fcel>$0<y^{+}<5$ $0<\frac{y}{\delta}<0,002$<fcel>$5<y^{+}<60$ $0,002<\frac{y}{\delta}<0,02$<fcel>$60<y^{+}<300$ $0,02<\frac{y}{\delta}<0,1$<fcel>$300<y^{+}<3000$ $0,1<\frac{y}{\delta}<1$<nl><fcel>Распределение скорости<fcel>$\frac{\overline{u}}{u_{\tau}}=y^{+}$<fcel>$\frac{\overline{u}}{u_{\tau}}=11\operatorname{arctg}\frac{y^{+}}{11}$ $(B_{q}=0; k_{+}=0)$<fcel>$\frac{\overline{u}}{u_{\tau}}=\frac{1}{k}\ln y^{+}+$ $+C(B_{q}, k)^{+}$<fcel>$\frac{u_{e}-u}{u_{\tau}}=2,5\ln\left(\frac{y}{\delta}\right)+$ $+\frac{\Pi(B_{q})}{k}\left[2-w\left(\frac{y}{\delta}\right)\right]$<nl><fcel>Турбулентная вязкость $v_{t}$<fcel>$v_{t}=ku_{\tau}y$<lcel><lcel><fcel>$v_{t}=\alpha_{1}u_{\tau}\delta$ $0,06\leqslant\alpha_{1}\leqslant0,075$<nl><fcel>Длина пути перемешивация $l$<fcel>$l=kyD$<lcel><lcel><fcel>$l\approx0,09\delta$<nl><fcel>Турбулентное число Прандтля $Pr_{t}$ (Pr>0,6)<fcel>$0,90<Pr_{t}<1,02$<lcel><lcel><fcel>$Pr_{t}=0,95-0,45\left(\frac{y}{\delta}\right)^{2}$<nl><fcel>Распределение температуры $\overline{T}$<fcel>$\overline{T}=T_{w}(1-\frac{T_{q}}{T_{w}})$<ecel><fcel>$\overline{T}=T_{w}-\frac{kq_{w}}{k\theta c_{p}\tau_{w}}-\frac{k\overline{u}^{2}}{2k\theta c_{p}}$<ecel><nl><fcel>Примечания<fcel>Зависит от скорости; не зависит от градиента давления<lcel><fcel>Градиент скорости не зависит от $v$<fcel>Зависит от градиента давления через параметр $\Pi$<nl>
```

### thermodynamic-values — 100%

```
<fcel>Величина<fcel>Обозначение $^{1}$<fcel>Единицы физических величин<nl><fcel>Энтальпия (удельная)<fcel>h<fcel>Дж/кг<nl><fcel>Внутренняя энергия (удельная)<fcel>u<fcel>Дж/кг<nl><fcel>Функция Гиббса, или свободная энтальпия (удельная)<fcel>$g = h - Ts$<fcel>Дж/кг<nl><fcel>Свободная энергия (удельная)<fcel>$f = u - Ts$<fcel>Дж/кг<nl><fcel>Энергия (удельная)<fcel>s<fcel>Дж/(кг·К)<nl><fcel>Химический потенциал<fcel>$\mu$<fcel>Дж/кг<nl><fcel>Удельная теплоемкость<fcel>$c_p, c_v$<fcel>Дж/(кг·К)<nl><fcel>Температура<fcel>T<fcel>К, °C<nl><fcel>Среднелогарифмическая разность температур<fcel>$\Delta T_{LM}$<fcel>К, °C<nl>
```

### indices — 100%

```
<fcel>Величина<fcel>Обозначение<fcel>Величина<fcel>Обозначение<nl><fcel>Стенка<fcel>w<fcel>Жидкость<fcel>l<nl><fcel>Объем<fcel>b<fcel>Газовая фаза<fcel>g<nl><fcel>Среднее значение<fcel>m<fcel>Вход<fcel>in<nl><fcel>Твердая фаза<fcel>s<fcel>Выход<fcel>out<nl>
```

### dimensionless-numbers — 84%

Missing: Обозначение и определение, Число Грасгофа, Число Гретха, Число Стэнтона

```
<fcel>Наименование<fcel>Обозиачение и определение<nl><fcel>Число Архимеда<fcel>$Ar=gl^{3}\Delta\rho/(v^{2}\rho)=gl^{3}\rho\Delta\rho/\eta^{2}$<nl><fcel>Число Био<fcel>$Bi=\alpha_{g}l/\lambda_{s}$ или $\alpha_{l}/\lambda_{s}$<nl><fcel>Эффективность<fcel>$E$<nl><fcel>Число Эйлера<fcel>$Eu=\Delta p/(\rho u^{2}/2)$<nl><fcel>Число Фурье<fcel>$Fo=kt/l^{2}=\lambda t(\rho c_{p}l^{2})$<nl><fcel>Число Фруда<fcel>$Fr=u^{2}/gl$<nl><fcel>Число Галилея<fcel>$Ga=l^{3}g/v^{2}=l^{3}g\rho^{2}/\eta^{2}$<nl><fcel>Число Грагофа<fcel>$Gr=gl^{3}\Delta\rho/(v^{2}\rho)=gl^{3}\rho\Delta\rho/\eta^{2}$<nl><fcel>Число Гретца<fcel>$Gz=ud^{2}/(kl)=ud^{2}\rho c_{p}/(λl)=PePr\frac{d}{l}$<nl><fcel>Число Кнудсена<fcel>$K\pi=l_{0}/l$, где $l_{0}$—длина свободного пробега молекул<nl><fcel>Число Льюиса<fcel>$Le=k/\delta=\lambda/(\rho c_{p}\delta)$<nl><fcel>Число Маха<fcel>$Ma=u/u_{звука}$<nl><fcel>Число единиц переноса<fcel>NTU<nl><fcel>Число Нуссельта<fcel>$Nu=\alpha l/\lambda$<nl><fcel>Число Пекле<fcel>$Pe=ul/k=ul\rho c_{p}/\lambda=RePr$<nl><fcel>Число фазового перехода$^{1}$<fcel>$Ph=c_{p}\Delta T/\Delta hgl$<nl><fcel>Число Прандтля<fcel>$Pr=v/k=\eta c_{p}/\lambda$<nl><fcel>Число Релея<fcel>$Ra=CrPr$<nl><fcel>Число Рейнольдса<fcel>$Re=ul/v=ul\rho/\eta=ml/\eta$<nl><fcel>Число Шмидта<fcel>$Sc=v/\delta=\eta\rho/\delta$<nl><fcel>Число Шервуда<fcel>$Sh=\beta l/\delta$<nl><fcel>Число Стентона<fcel>$St=\alpha/(\rho uc_{p})=Nu/(RePr)$<nl><fcel>Число Струхаля<fcel>$Sr=fl/u$<nl><fcel>Число Вебера<fcel>$We=u^{2}\rho l/\sigma$<nl>
```

### reaction-values — 92%

Missing: Единицы физических величин

```
<fcel>Величина<fcel>Обозначение<fcel>Единяцы физических величин<nl><fcel>Энтальпия реакции, энтальпия фазового перехода, скрытая теплота<fcel>$\Delta h$<fcel>Дж/кг<nl><fcel>Энергия активации<fcel>$\Delta E$<fcel>Дж/кг<nl><fcel>Константа равновесия<fcel>$K$<fcel>Различные<nl><fcel>Константа скорости реакции<fcel>$k$<fcel>Различные<nl><fcel>Скорость реакции<fcel>$r$<fcel>моль/($m^{3}$·$c$)<nl><fcel>Коэффициент активности<fcel>$\gamma_{l}$<fcel>-<nl><fcel>Коэффициент летучести<fcel>$\gamma_{g}$<fcel>-<nl><fcel>Стехиометрические коэффициенты<fcel>$\nu_{i}$<fcel>-<nl>
```

### physical-constants — 100%

```
<fcel>Величина<fcel>Обозна-чение<fcel>Единицы физических величин<nl><fcel>Универсальная газо-вая постоянная<fcel>$\bar{R}$<fcel>8,314 Дж/(моль·К)<nl><fcel>Число Лошмидта<fcel>$\bar{L}$<fcel>2,6872·$10^{19}$ $см^{-3}$<nl><fcel>Число Авогадро<fcel>$\bar{L}$<fcel>6,0252·$10^{23}$ 1/моль<nl><fcel>Постоянная Стефана—Больцмана<fcel>$C_{s}$<fcel>5,6697·$10^{-8}$ Вt/(м$^{2}$·К$^{4}$)<nl><fcel>Ускорение силы тяжести<fcel>g<fcel>$м/с^{2}$<nl><fcel>Стандартное ускорение силы тяжести<fcel>$g_{n}$<fcel>9,8 $м/с^{2}$<nl>
```

## MinerU2.5-Pro, Q8_0 (the project's own conversion)

The prompt: `Table Recognition:`

### thermo-functions — 94%

Missing: Соотношение взаимности

```
<fcel>Функция<fcel>Символ<fcel>Определение<fcel>Дифференциальное уравнение<fcel>Функциональная зависимость<nl>
<fcel>Внутренняя энергия<fcel>U<fcel>-<fcel>TdS-pdV=dU<fcel>U=f(S,V)<nl>
<fcel>Энтальпия<fcel>H<fcel>U+pV<fcel>TdS+Vdp=dH<fcel>H=f(S,p)<nl>
<fcel>Свободная энергия<fcel>F<fcel>U-TS<fcel>-(pdV+SdT)=dF<fcel>F=f(V,T)<nl>
<fcel>Термодинамический потенциал<fcel>Ф<fcel>U-TS+pV<fcel>Vdp-SdT=dΦ<fcel>Φ=f(p,T)<nl>
<fcel>Продолжение табл 5.1<lcel><lcel><lcel><lcel><nl>
<fcel>Функция<fcel>Уравнение в частных производных<lcel><fcel>Значения частных производных<fcel>Соотношения взаимности (уравнения Максвелла)<nl>
<fcel>Внутренняя энергия<fcel>dU=(∂U/∂S)v dS++(∂U/∂V)s dV<lcel><fcel>(∂U/∂S)v = T; (∂U/∂V)s = -p<fcel>(∂T/∂V)s = -(∂p/∂S)v<nl>
<fcel>Энтальпия<fcel>dH=(∂H/∂S)p dS++(∂H/∂p)s dp<lcel><fcel>(∂H/∂S)p = T; (∂H/∂p)s = V<fcel>(∂T/∂p)s = -(∂V/∂S)p<nl>
<fcel>Свободная энергия<fcel>dF=(∂F/∂V)T dV ++(∂F/∂T)v dT<lcel><fcel>(∂F/∂V)T = -p; (∂F/∂T)v = -S<fcel>(∂p/∂T)v = -(∂S/∂V)T<nl>
<fcel>Термодинамический потенциал<fcel>dΦ=(∂Φ/∂p)T dp ++(∂Φ/∂T)p dT<lcel><fcel>(∂Φ/∂p)T = V; (∂Φ/∂T)p = -S<fcel>(∂V/∂T)p = -(∂S/∂p)T<nl>
<|im_end|>
```

### phase-equilibrium — 87%

Missing: н-Гептан, н-Октан, н-Декан, Топливно-воздушная смесь

```
<fcel>Компонент<fcel>Число киломолей в исходной смеси \( N_{i0} \)<fcel>Молярная доля в жидкой фазе \( x_{i0} \)<fcel>\( K_{173^\circ} \)<fcel>\( K_i/K_{173^\circ} \)<fcel>\( K_i \)<fcel>Молярная доля пара (\( \Delta N_i/N_{\Sigma 0} \)),\( i_{\pi, \mu, i} \)<fcel>\( i_{\pi, \mu}=0,262 \)<lcel><lcel><lcel><nl>
<ucel><ucel><ucel><ucel><ucel><ucel><ucel><fcel>Число киломолей паров \( \Delta N_i \)<fcel>\( n_i = \frac{\Delta N_i}{\Delta N_\Sigma + N_\bullet} \)<fcel>\( x_i = \frac{n_i}{K_i} \)<fcel>\( p_i = p \cdot n_i \)\( p_i, \text{бар} \)<nl>
<fcel>\( n \)-Гептан \( C_7H_{16} \)<fcel>1,53<fcel>0,3<fcel>0,0012<fcel>15<fcel>0,018<fcel>0,1515<fcel>0,776<fcel>\( 3,59 \cdot 10^{-3} \)<fcel>0,2<fcel>0,0359<nl>
<fcel>\( n \)-Октан \( C_8H_{18} \)<fcel>1,5<fcel>0,29<ucel><fcel>5,8<fcel>0,007<fcel>0,0852<fcel>0,436<fcel>\( 2,02 \cdot 10^{-3} \)<fcel>0,29<fcel>0,0202<nl>
<fcel>\( n \)-Декан \( C_{10}H_{22} \)<fcel>2,09<fcel>0,41<ucel><fcel>1<fcel>0,0012<fcel>0,0255<fcel>0,1306<fcel>\( 6,05 \cdot 10^{-4} \)<fcel>0,51<fcel>0,0061<nl>
<fcel>Воздух<fcel>\( N_0=214,53 \)<fcel>-<ecel><fcel>-<fcel>-<fcel>-<fcel>-<fcel>0,994<fcel>-<fcel>10<nl>
<fcel>Топливная смесь<fcel>\( N_{\Sigma 0}=5,12 \)<fcel>1,0<ecel><fcel>-<fcel>-<fcel>0,262<fcel>\( \Delta N_\Sigma=1,343 \)<fcel>-<fcel>1,0<fcel>-<nl>
<fcel>Топливо-воздушная смесь<fcel>\( N_0+N_{\Sigma 0}=219,65 \)<fcel>-<ecel><fcel>-<fcel>-<fcel>-<fcel>\( N_0+\Delta N_\Sigma=215,87 \)<fcel>1,0002<fcel>-<fcel>10,06<nl>
<|im_end|>
```

### boundary-layers — 94%

Missing: Турбулентное число Прандтля

```
<fcel>Параметры пограничного слоя<fcel>Внутренний пристенный слой<lcel><fcel>Область логарифмнеч-ского закона (закона стенки)<fcel>Внешний слой<nl>
<ucel><fcel>Вязкий подслой<fcel>Переходный слой<ucel><fcel>Закон следа<nl>
<fcel>Область внутри погра-ничного слоя (прибли-женно)<fcel>\( 0 < y^{+} < 5 \)\( 0 < \frac{y}{\delta} < 0,002 \)<fcel>\( 5 < y^{+} < 60 \)\( 0,002 < \frac{y}{\delta} < 0,02 \)<fcel>\( 60 < y^{+} < 300 \)\( 0,02 < \frac{y}{\delta} < 0,1 \)<fcel>\( 300 < y^{+} < 3000 \)\( 0,1 < \frac{y}{\delta} < 1 \)<nl>
<fcel>Распределение скоро-сти<fcel>\( \frac{\overline{u}}{u_{\tau}} = y^{+} \)<fcel>\( \frac{\overline{u}}{u_{\tau}} = 11 \arctan \frac{y^{+}}{11} \)\( (B_{q} = 0; k+ = 0) \)<fcel>\( \frac{\overline{u}}{u_{\tau}} = \frac{1}{k} \ln y^{+} + C(B_{q}, k)^{+} \)<fcel>\( \frac{u_{e} - u}{u_{\tau}} = 2,5 \ln \left( \frac{y}{\delta} \right) + + \frac{\Pi(B_{q})}{k} \left[ 2 - w \left( \frac{y}{\delta} \right) \right] \)<nl>
<fcel>Турбулентная вяз-кость \( v_{t} \)<fcel>\( v_{t} = ku_{\tau}y \)<lcel><lcel><fcel>\( v_{t} = \alpha_{1}u_{\tau}\delta \)\( 0,06 \leqslant \alpha_{1} \leqslant 0,075 \)<nl>
<fcel>Длина пути перемеши-вания \( l \)<fcel>\( l = kyD \)<lcel><lcel><fcel>\( l \approx 0,098 \)<nl>
<fcel>Турбулентное число Прандля \( Pr_{t} \) (Pr>0,6)<fcel>\( 0,90 < Pr_{t} < 1,02 \)<lcel><lcel><fcel>\( Pr_{t} = 0,95 - 0,45 \left( \frac{y}{\delta} \right)^{2} \)<nl>
<fcel>Распределение темпе-ратуры \( \overline{T} \)<fcel>\( \overline{T} = T_{w}(1 - B_{q}Pr_{w}y^{+}) \)<ecel><fcel>\( \overline{T} = T_{w} - \frac{k\dot{q}_{w}}{k\theta c_{p}\tau_{w}} - \frac{k\overline{u}^{2}}{2k\theta c_{p}} \)<ecel><nl>
<fcel>Примечания<fcel>Зависит от скорости; не зависит от гра-диента давления<lcel><fcel>Градиент скорости не зависит от \( \nu \)<fcel>Зависит от градиента давления через параметр П<nl>
<fcel>Примечание. \( a_{k} = 0,41 \) (константа Кармана); \( k_{0} = 0,45 \); \( B_{q} = \text{см. (187)} \); \( k^{+} - \text{см. (188)} \); \( D - \text{см. (204)} \); \( w(y/\delta) = 2 \sin^{2}[\pi y/(2\delta)] \); \( C(B_{q}, k^{+}) = 5,2 + 30,7 \) \( B_{q} + 226 \) \( B^{2}q \), \( 0 < k^{+} < 5 - \) гнравлическн гладкая шероховатость; \( C(0, k^{+}) = 8,5 - 2,5 \ln k^{+} \), \( 60 < k^{+} - \) полностью выраженная шероховатость.<lcel><lcel><lcel><lcel><nl><|im_end|>
```

### thermodynamic-values — 92%

Missing: К, °C

```
<fcel>Величина<fcel>Обозначение1<fcel>Единицы физических величин<nl>
<fcel>Энтальпия (удельная)<fcel>\( h \)<fcel>Дж/кг<nl>
<fcel>Внутренняя энергия (удельная)<fcel>\( u \)<fcel>Дж/кг<nl>
<fcel>Функция Гиббса, или свободная энтальпия (удельная)<fcel>\( g = h - Ts \)<fcel>Дж/кг<nl>
<fcel>Свободная энергия (удельная)<fcel>\( f = u - Ts \)<fcel>Дж/кг<nl>
<fcel>Энергия (удельная)<fcel>\( s \)<fcel>Дж/(кг·К)<nl>
<fcel>Химический потенциал<fcel>\( \mu \)<fcel>Дж/кг<nl>
<fcel>Удельная теплоемкость<fcel>\( c_{p}, c_{v} \)<fcel>Дж/(кг·К)<nl>
<fcel>Температура<fcel>\( T \)<fcel>К, °С<nl>
<fcel>Среднелогарифмическая разность температур<fcel>\( \Delta T_{LM} \)<fcel>К, °С<nl>
<|im_end|>
```

### indices — 100%

```
<fcel>Величина<fcel>Обозначение<fcel>Величина<fcel>Обозначение<nl>
<fcel>Стенка<fcel>\( w \)<fcel>Жидкость<fcel>\( l \)<nl>
<fcel>Объем<fcel>\( b \)<fcel>Газовая фаза<fcel>\( g \)<nl>
<fcel>Среднее значение<fcel>\( m \)<fcel>Вход<fcel>\( \text{ип} \)<nl>
<fcel>Твердая фаза<fcel>\( s \)<fcel>Выход<fcel>out<nl>
<|im_end|>
```

### dimensionless-numbers — 92%

Missing: Число Гретха, Число Стэнтона

```
<fcel>Наименование<fcel>Обозначение и определение<nl>
<fcel>Число Архимеда<fcel>\( \text{Ar} = gl^{3}\Delta\rho/(v^{2}\rho) = gl^{3}\rho\Delta\rho/\eta^{2} \)<nl>
<fcel>Число Био<fcel>\( \text{Bi} = \alpha_{g}l/\lambda_{s} \) или \( \alpha l_{l}/\lambda_{s} \)<nl>
<fcel>Эффективность<fcel>\( E \)<nl>
<fcel>Число Эйлера<fcel>\( \text{Eu} = \Delta p/(\rho u^{2}/2) \)<nl>
<fcel>Число Фурье<fcel>\( \text{Fo} = kt/l^{2} = \lambda t(\rho c_{p}l^{2}) \)<nl>
<fcel>Число Фруда<fcel>\( \text{Fr} = u^{2}/gl \)<nl>
<fcel>Число Галилея<fcel>\( \text{Ga} = l^{3}g/v^{2} = l^{3}g\rho^{2}/\eta^{2} \)<nl>
<fcel>Число Грасгофа<fcel>\( \text{Gr} = gl^{3}\Delta\rho/(v^{2}\rho) = gl^{3}\rho\Delta\rho/\eta^{2} \)<nl>
<fcel>Число Гретца<fcel>\( \text{Gz} = ud^{2}/(kl) = ud^{2}\rho c_{p}/(\lambda l) = \text{PePr} \frac{d}{l} \)<nl>
<fcel>Число Кнудсена<fcel>\( \text{Kn} = l_{0}/l, \text{ где } l_{0} \text{ — длина свободного пробега молекул} \)<nl>
<fcel>Число Льюиса<fcel>\( \text{Le} = k/\delta = \lambda/(\rho c_{p}\delta) \)<nl>
<fcel>Число Маха<fcel>\( \text{Ma} = u/u_{эвука} \)<nl>
<fcel>Число единиц переноса<fcel>NTU<nl>
<fcel>Число Нуссельта<fcel>\( \text{Nu} = \alpha l/\lambda \)<nl>
<fcel>Число Пекле<fcel>\( \text{Pe} = ul/k = ul\rho c_{p}/\lambda = \text{RePr} \)<nl>
<fcel>Число фазового перехода1<fcel>\( \text{Ph} = c_{p}\Delta T/\Delta hgl \)<nl>
<fcel>Число Прандтля<fcel>\( \text{Pr} = v/k = \eta c_{p}/\lambda \)<nl>
<fcel>Число Релея<fcel>\( \text{Ra} = \text{CrPr} \)<nl>
<fcel>Число Рейнольдса<fcel>\( \text{Re} = ul/v = ul\rho/\eta = ml/\eta \)<nl>
<fcel>Число Шмидта<fcel>\( \text{Sc} = v/\delta = \eta\rho/\delta \)<nl>
<fcel>Число Шервуда<fcel>\( \text{Sh} = \beta l/\delta \)<nl>
<fcel>Число Стентоиа<fcel>\( \text{St} = \alpha/(\rho u c_{p}) = \text{Nu}/(\text{RePr}) \)<nl>
<fcel>Число Струхаля<fcel>\( \text{Sr} = fl/u \)<nl>
<fcel>Число Вебера<fcel>\( \text{We} = u^{2}\rho l/\sigma \)<nl><|im_end|>
```

### reaction-values — 100%

```
<fcel>Величина<fcel>Обозначение<fcel>Единицы физических величин<nl>
<fcel>Энтальпия реакции, энтальпия фазового перехода, скрытая теплота<fcel>\( \Delta h \)<fcel>Дж/кг<nl>
<fcel>Энергия активации<fcel>\( \Delta E \)<fcel>Дж/кг<nl>
<fcel>Константа равновесия<fcel>\( K \)<fcel>Различные<nl>
<fcel>Константа скорости реакции<fcel>\( k \)<fcel>Различные<nl>
<fcel>Скорость реакции<fcel>\( r \)<fcel>моль/(м3·с)<nl>
<fcel>Коэффициент активности<fcel>\( \gamma_{l} \)<fcel>—<nl>
<fcel>Коэффициент летучести<fcel>\( \gamma_{g} \)<fcel>—<nl>
<fcel>Стехиометрические коэффициенты<fcel>\( \nu_{i} \)<fcel>—<nl>
<|im_end|>
```

### physical-constants — 93%

Missing: Постоянная Стефана

```
<fcel>Величина<fcel>Обозначение<fcel>Единицы физических величин<nl>
<fcel>Универсальная газовая постоянная<fcel>\( \tilde{R} \)<fcel>\( 8,314 \text{ Дж}/(\text{моль} \cdot \text{К}) \)<nl>
<fcel>Число Лошмидта<fcel>\( \tilde{L} \)<fcel>\( 2,6872 \cdot 10^{19} \text{ см}^{-3} \)<nl>
<fcel>Число Авогадро<fcel>\( \tilde{L} \)<fcel>\( 6,0252 \cdot 10^{23} \text{ 1/моль} \)<nl>
<fcel>Постоянная Стедана—Больцмана<fcel>\( C_s \)<fcel>\( 5,6697 \cdot 10^{-8} \text{ Вт}/(\text{м}^2 \cdot \text{К}^4) \)<nl>
<fcel>Ускорение силы тяжести<fcel>\( g \)<fcel>\( \text{м/с}^2 \)<nl>
<fcel>Стандартное ускорение силы тяжести<fcel>\( g_n \)<fcel>\( 9,8 \text{ м/с}^2 \)<nl>
<|im_end|>
```

## MinerU2.5-Pro, Q8_0 (the community packaging)

The prompt: `Table Recognition:`

### thermo-functions — 94%

Missing: Соотношение взаимности

```
<fcel>Функция<fcel>Символ<fcel>Определение<fcel>Дифференциальное уравнение<fcel>Функциональная зависимость<nl>
<fcel>Внутренняя энергия<fcel>U<fcel>-<fcel>TdS-pdV=dU<fcel>U=f(S,V)<nl>
<fcel>Энтальпия<fcel>H<fcel>U+pV<fcel>TdS+Vdp=dH<fcel>H=f(S,p)<nl>
<fcel>Свободная энергия<fcel>F<fcel>U-TS<fcel>-(pdV+SdT)=dF<fcel>F=f(V,T)<nl>
<fcel>Термодинамический потенциал<fcel>Ф<fcel>U-TS+pV<fcel>Vdp-SdT=dΦ<fcel>Φ=f(p,T)<nl>
<fcel>Продолжение табл 5.1<lcel><lcel><lcel><lcel><nl>
<fcel>Функция<fcel>Уравнение в частных производных<lcel><fcel>Значения частных производных<fcel>Соотношения взаимности (уравнения Максвелла)<nl>
<fcel>Внутренняя энергия<fcel>dU=(∂U/∂S)v dS++(∂U/∂V)s dV<lcel><fcel>(∂U/∂S)v = T; (∂U/∂V)s = -p<fcel>(∂T/∂V)s = -(∂p/∂S)v<nl>
<fcel>Энтальпия<fcel>dH=(∂H/∂S)p dS++(∂H/∂p)s dp<lcel><fcel>(∂H/∂S)p = T; (∂H/∂p)s = V<fcel>(∂T/∂p)s = -(∂V/∂S)p<nl>
<fcel>Свободная энергия<fcel>dF=(∂F/∂V)T dV ++(∂F/∂T)v dT<lcel><fcel>(∂F/∂V)T = -p; (∂F/∂T)v = -S<fcel>(∂p/∂T)v = -(∂S/∂V)T<nl>
<fcel>Термодинамический потенциал<fcel>dΦ=(∂Φ/∂p)T dp ++(∂Φ/∂T)p dT<lcel><fcel>(∂Φ/∂p)T = V; (∂Φ/∂T)p = -S<fcel>(∂V/∂T)p = -(∂S/∂p)T<nl>
<|im_end|>
```

### phase-equilibrium — 87%

Missing: н-Гептан, н-Октан, н-Декан, Топливно-воздушная смесь

```
<fcel>Компонент<fcel>Число киломолей в исходной смеси \( N_{i0} \)<fcel>Молярная доля в жидкой фазе \( x_{i0} \)<fcel>\( K_{173^\circ} \)<fcel>\( K_i/K_{173^\circ} \)<fcel>\( K_i \)<fcel>Молярная доля пара (\( \Delta N_i/N_{\Sigma 0} \)),\( i_{\pi, \mu, i} \)<fcel>\( i_{\pi, \mu}=0,262 \)<lcel><lcel><lcel><nl>
<ucel><ucel><ucel><ucel><ucel><ucel><ucel><fcel>Число киломолей паров \( \Delta N_i \)<fcel>\( n_i = \frac{\Delta N_i}{\Delta N_\Sigma + N_\bullet} \)<fcel>\( x_i = \frac{n_i}{K_i} \)<fcel>\( p_i = p \cdot n_i \)\( p_i, \text{бар} \)<nl>
<fcel>\( n \)-Гептан \( C_7H_{16} \)<fcel>1,53<fcel>0,3<fcel>0,0012<fcel>15<fcel>0,018<fcel>0,1515<fcel>0,776<fcel>\( 3,59 \cdot 10^{-3} \)<fcel>0,2<fcel>0,0359<nl>
<fcel>\( n \)-Октан \( C_8H_{18} \)<fcel>1,5<fcel>0,29<ucel><fcel>5,8<fcel>0,007<fcel>0,0852<fcel>0,436<fcel>\( 2,02 \cdot 10^{-3} \)<fcel>0,29<fcel>0,0202<nl>
<fcel>\( n \)-Декан \( C_{10}H_{22} \)<fcel>2,09<fcel>0,41<ucel><fcel>1<fcel>0,0012<fcel>0,0255<fcel>0,1306<fcel>\( 6,05 \cdot 10^{-4} \)<fcel>0,51<fcel>0,0061<nl>
<fcel>Воздух<fcel>\( N_0=214,53 \)<fcel>-<ecel><fcel>-<fcel>-<fcel>-<fcel>-<fcel>0,994<fcel>-<fcel>10<nl>
<fcel>Топливная смесь<fcel>\( N_{\Sigma 0}=5,12 \)<fcel>1,0<ecel><fcel>-<fcel>-<fcel>0,262<fcel>\( \Delta N_\Sigma=1,343 \)<fcel>-<fcel>1,0<fcel>-<nl>
<fcel>Топливо-воздушная смесь<fcel>\( N_0+N_{\Sigma 0}=219,65 \)<fcel>-<ecel><fcel>-<fcel>-<fcel>-<fcel>\( N_0+\Delta N_\Sigma=215,87 \)<fcel>1,0002<fcel>-<fcel>10,06<nl>
<|im_end|>
```

### boundary-layers — 94%

Missing: Турбулентное число Прандтля

```
<fcel>Параметры пограничного слоя<fcel>Внутренний пристенный слой<lcel><fcel>Область логарифмнеч-ского закона (закона стенки)<fcel>Внешний слой<nl>
<ucel><fcel>Вязкий подслой<fcel>Переходный слой<ucel><fcel>Закон следа<nl>
<fcel>Область внутри погра-ничного слоя (прибли-женно)<fcel>\( 0 < y^{+} < 5 \)\( 0 < \frac{y}{\delta} < 0,002 \)<fcel>\( 5 < y^{+} < 60 \)\( 0,002 < \frac{y}{\delta} < 0,02 \)<fcel>\( 60 < y^{+} < 300 \)\( 0,02 < \frac{y}{\delta} < 0,1 \)<fcel>\( 300 < y^{+} < 3000 \)\( 0,1 < \frac{y}{\delta} < 1 \)<nl>
<fcel>Распределение скоро-сти<fcel>\( \frac{\overline{u}}{u_{\tau}} = y^{+} \)<fcel>\( \frac{\overline{u}}{u_{\tau}} = 11 \arctan \frac{y^{+}}{11} \)\( (B_{q} = 0; k+ = 0) \)<fcel>\( \frac{\overline{u}}{u_{\tau}} = \frac{1}{k} \ln y^{+} + C(B_{q}, k)^{+} \)<fcel>\( \frac{u_{e} - u}{u_{\tau}} = 2,5 \ln \left( \frac{y}{\delta} \right) + + \frac{\Pi(B_{q})}{k} \left[ 2 - w \left( \frac{y}{\delta} \right) \right] \)<nl>
<fcel>Турбулентная вяз-кость \( v_{t} \)<fcel>\( v_{t} = ku_{\tau}y \)<lcel><lcel><fcel>\( v_{t} = \alpha_{1}u_{\tau}\delta \)\( 0,06 \leqslant \alpha_{1} \leqslant 0,075 \)<nl>
<fcel>Длина пути перемеши-вания \( l \)<fcel>\( l = kyD \)<lcel><lcel><fcel>\( l \approx 0,098 \)<nl>
<fcel>Турбулентное число Прандля \( Pr_{t} \) (Pr>0,6)<fcel>\( 0,90 < Pr_{t} < 1,02 \)<lcel><lcel><fcel>\( Pr_{t} = 0,95 - 0,45 \left( \frac{y}{\delta} \right)^{2} \)<nl>
<fcel>Распределение темпе-ратуры \( \overline{T} \)<fcel>\( \overline{T} = T_{w}(1 - B_{q}Pr_{w}y^{+}) \)<ecel><fcel>\( \overline{T} = T_{w} - \frac{k\dot{q}_{w}}{k\theta c_{p}\tau_{w}} - \frac{k\overline{u}^{2}}{2k\theta c_{p}} \)<ecel><nl>
<fcel>Примечания<fcel>Зависит от скорости; не зависит от гра-диента давления<lcel><fcel>Градиент скорости не зависит от \( \nu \)<fcel>Зависит от градиента давления через параметр П<nl>
<fcel>Примечание. \( a_{k} = 0,41 \) (константа Кармана); \( k_{0} = 0,45 \); \( B_{q} = \text{см. (187)} \); \( k^{+} - \text{см. (188)} \); \( D - \text{см. (204)} \); \( w(y/\delta) = 2 \sin^{2}[\pi y/(2\delta)] \); \( C(B_{q}, k^{+}) = 5,2 + 30,7 \) \( B_{q} + 226 \) \( B^{2}q \), \( 0 < k^{+} < 5 - \) гнравлическн гладкая шероховатость; \( C(0, k^{+}) = 8,5 - 2,5 \ln k^{+} \), \( 60 < k^{+} - \) полностью выраженная шероховатость.<lcel><lcel><lcel><lcel><nl><|im_end|>
```

### thermodynamic-values — 92%

Missing: К, °C

```
<fcel>Величина<fcel>Обозначение1<fcel>Единицы физических величин<nl>
<fcel>Энтальпия (удельная)<fcel>\( h \)<fcel>Дж/кг<nl>
<fcel>Внутренняя энергия (удельная)<fcel>\( u \)<fcel>Дж/кг<nl>
<fcel>Функция Гиббса, или свободная энтальпия (удельная)<fcel>\( g = h - Ts \)<fcel>Дж/кг<nl>
<fcel>Свободная энергия (удельная)<fcel>\( f = u - Ts \)<fcel>Дж/кг<nl>
<fcel>Энергия (удельная)<fcel>\( s \)<fcel>Дж/(кг·К)<nl>
<fcel>Химический потенциал<fcel>\( \mu \)<fcel>Дж/кг<nl>
<fcel>Удельная теплоемкость<fcel>\( c_{p}, c_{v} \)<fcel>Дж/(кг·К)<nl>
<fcel>Температура<fcel>\( T \)<fcel>К, °С<nl>
<fcel>Среднелогарифмическая разность температур<fcel>\( \Delta T_{LM} \)<fcel>К, °С<nl>
<|im_end|>
```

### indices — 100%

```
<fcel>Величина<fcel>Обозначение<fcel>Величина<fcel>Обозначение<nl>
<fcel>Стенка<fcel>\( w \)<fcel>Жидкость<fcel>\( l \)<nl>
<fcel>Объем<fcel>\( b \)<fcel>Газовая фаза<fcel>\( g \)<nl>
<fcel>Среднее значение<fcel>\( m \)<fcel>Вход<fcel>\( \text{ип} \)<nl>
<fcel>Твердая фаза<fcel>\( s \)<fcel>Выход<fcel>out<nl>
<|im_end|>
```

### dimensionless-numbers — 92%

Missing: Число Гретха, Число Стэнтона

```
<fcel>Наименование<fcel>Обозначение и определение<nl>
<fcel>Число Архимеда<fcel>\( \text{Ar} = gl^{3}\Delta\rho/(v^{2}\rho) = gl^{3}\rho\Delta\rho/\eta^{2} \)<nl>
<fcel>Число Био<fcel>\( \text{Bi} = \alpha_{g}l/\lambda_{s} \) или \( \alpha l_{l}/\lambda_{s} \)<nl>
<fcel>Эффективность<fcel>\( E \)<nl>
<fcel>Число Эйлера<fcel>\( \text{Eu} = \Delta p/(\rho u^{2}/2) \)<nl>
<fcel>Число Фурье<fcel>\( \text{Fo} = kt/l^{2} = \lambda t(\rho c_{p}l^{2}) \)<nl>
<fcel>Число Фруда<fcel>\( \text{Fr} = u^{2}/gl \)<nl>
<fcel>Число Галилея<fcel>\( \text{Ga} = l^{3}g/v^{2} = l^{3}g\rho^{2}/\eta^{2} \)<nl>
<fcel>Число Грасгофа<fcel>\( \text{Gr} = gl^{3}\Delta\rho/(v^{2}\rho) = gl^{3}\rho\Delta\rho/\eta^{2} \)<nl>
<fcel>Число Гретца<fcel>\( \text{Gz} = ud^{2}/(kl) = ud^{2}\rho c_{p}/(\lambda l) = \text{PePr} \frac{d}{l} \)<nl>
<fcel>Число Кнудсена<fcel>\( \text{Kn} = l_{0}/l, \text{ где } l_{0} \text{ — длина свободного пробега молекул} \)<nl>
<fcel>Число Льюиса<fcel>\( \text{Le} = k/\delta = \lambda/(\rho c_{p}\delta) \)<nl>
<fcel>Число Маха<fcel>\( \text{Ma} = u/u_{эвука} \)<nl>
<fcel>Число единиц переноса<fcel>NTU<nl>
<fcel>Число Нуссельта<fcel>\( \text{Nu} = \alpha l/\lambda \)<nl>
<fcel>Число Пекле<fcel>\( \text{Pe} = ul/k = ul\rho c_{p}/\lambda = \text{RePr} \)<nl>
<fcel>Число фазового перехода1<fcel>\( \text{Ph} = c_{p}\Delta T/\Delta hgl \)<nl>
<fcel>Число Прандтля<fcel>\( \text{Pr} = v/k = \eta c_{p}/\lambda \)<nl>
<fcel>Число Релея<fcel>\( \text{Ra} = \text{CrPr} \)<nl>
<fcel>Число Рейнольдса<fcel>\( \text{Re} = ul/v = ul\rho/\eta = ml/\eta \)<nl>
<fcel>Число Шмидта<fcel>\( \text{Sc} = v/\delta = \eta\rho/\delta \)<nl>
<fcel>Число Шервуда<fcel>\( \text{Sh} = \beta l/\delta \)<nl>
<fcel>Число Стентоиа<fcel>\( \text{St} = \alpha/(\rho u c_{p}) = \text{Nu}/(\text{RePr}) \)<nl>
<fcel>Число Струхаля<fcel>\( \text{Sr} = fl/u \)<nl>
<fcel>Число Вебера<fcel>\( \text{We} = u^{2}\rho l/\sigma \)<nl><|im_end|>
```

### reaction-values — 100%

```
<fcel>Величина<fcel>Обозначение<fcel>Единицы физических величин<nl>
<fcel>Энтальпия реакции, энтальпия фазового перехода, скрытая теплота<fcel>\( \Delta h \)<fcel>Дж/кг<nl>
<fcel>Энергия активации<fcel>\( \Delta E \)<fcel>Дж/кг<nl>
<fcel>Константа равновесия<fcel>\( K \)<fcel>Различные<nl>
<fcel>Константа скорости реакции<fcel>\( k \)<fcel>Различные<nl>
<fcel>Скорость реакции<fcel>\( r \)<fcel>моль/(м3·с)<nl>
<fcel>Коэффициент активности<fcel>\( \gamma_{l} \)<fcel>—<nl>
<fcel>Коэффициент летучести<fcel>\( \gamma_{g} \)<fcel>—<nl>
<fcel>Стехиометрические коэффициенты<fcel>\( \nu_{i} \)<fcel>—<nl>
<|im_end|>
```

### physical-constants — 93%

Missing: Постоянная Стефана

```
<fcel>Величина<fcel>Обозначение<fcel>Единицы физических величин<nl>
<fcel>Универсальная газовая постоянная<fcel>\( \tilde{R} \)<fcel>\( 8,314 \text{ Дж}/(\text{моль} \cdot \text{К}) \)<nl>
<fcel>Число Лошмидта<fcel>\( \tilde{L} \)<fcel>\( 2,6872 \cdot 10^{19} \text{ см}^{-3} \)<nl>
<fcel>Число Авогадро<fcel>\( \tilde{L} \)<fcel>\( 6,0252 \cdot 10^{23} \text{ 1/моль} \)<nl>
<fcel>Постоянная Стедана—Больцмана<fcel>\( C_s \)<fcel>\( 5,6697 \cdot 10^{-8} \text{ Вт}/(\text{м}^2 \cdot \text{К}^4) \)<nl>
<fcel>Ускорение силы тяжести<fcel>\( g \)<fcel>\( \text{м/с}^2 \)<nl>
<fcel>Стандартное ускорение силы тяжести<fcel>\( g_n \)<fcel>\( 9,8 \text{ м/с}^2 \)<nl>
<|im_end|>
```

## GLM-OCR, Q8_0

The prompt: `Table Recognition:`

### thermo-functions — 75%

Missing: Продолжение табл 5.1, Уравнение в частных производных, Значения частных производных, Соотношение взаимности

```

<table border="1"><tr><td>Функция</td><td>Символ</td><td>Определение</td><td>Дифференциальное уравнение</td><td>Функциональная зависимость</td></tr><tr><td>Внутренняя энергия</td><td>U</td><td>-</td><td>TdS-pdV=dU</td><td>U=f(S,V)</td></tr><tr><td>Энтальпия</td><td>H</td><td>U+pV</td><td>TdS+Vdp=dH</td><td>H=f(S,p)</td></tr><tr><td>Свободная энергия</td><td>F</td><td>U-TS</td><td>-(pdV+SdT)=dF</td><td>F=f(V,T)</td></tr><tr><td>Термодина-мический потенциал</td><td>Φ</td><td>U-TS+pV</td><td>Vdp-SdT=dΦ</td><td>Φ=f(p,T)</td></tr><tr><td colspan="5">Prodолжение табл 5.1</td></tr><tr><td>Функция</td><td colspan="2">Уравнение в частих произвольных</td><td>Значения частных произвольных</td><td>Соответствия взаимности (уравнения Максвелла)</td></tr><tr><td>Внутренняя энергия</td><td colspan="2">dU=($\frac{\partial U}{\partial S}$)v dS+($\frac{\partial U}{\partial V}$)s dV</td><td>($\frac{\partial U}{\partial S}$)v=T;($\frac{\partial U}{\partial V}$)s=-p</td><td>($\frac{\partial T}{\partial V}$)s=-($\frac{\partial p}{\partial S}$)v</td></tr><tr><td>Энтальпия</td><td colspan="2">dH=($\frac{\partial H}{\partial S}$)p dS+($\frac{\partial H}{\partial p}$)s dp</td><td>($\frac{\partial H}{\partial S}$)p=T;($\frac{\partial H}{\partial p}$)s=V</td><td>($\frac{\partial T}{\partial p}$)s=-($\frac{\partial V}{\partial S}$)p</td></tr><tr><td>Свободная энергия</td><td colspan="2">dF=($\frac{\partial F}{\partial V}$)T dV+($\frac{\partial F}{\partial T}$)v dT</td><td>($\frac{\partial F}{\partial V}$)T=-p;($\frac{\partial F}{\partial T}$)v=-S</td><td>($\frac{\partial p}{\partial T}$)v=-($\frac{\partial S}{\partial V}$)T</td></tr><tr><td>Термодина-мический потенциал</td><td colspan="2">dΦ=($\frac{\partial \Phi}{\partial p}$)T dp+($\frac{\partial \Phi}{\partial T}$)p dp</td><td>($\frac{\partial \Phi}{\partial p}$)T=V;($\frac{\partial \Phi}{\partial T}$)p=-S</td><td>($\frac{\partial V}{\partial T}$)p=-($\frac{\partial S}{\partial p}$)T</td></tr></table>
```

### phase-equilibrium — 80%

Missing: Число киломолей в исходной смеси, Число киломолей паров, н-Гептан, н-Октан, н-Декан, Топливно-воздушная смесь

```

<table border="1"><tr><td rowspan="2">Компонент</td><td rowspan="2">Число кипомолей в исходной смеси $N_{i0}$</td><td rowspan="2">Молярная доля в жидкой фазе $x_{i0}$</td><td rowspan="2">$K_{173}^{\circ}$</td><td rowspan="2">$K_{i}/K_{173}^{\circ}$</td><td rowspan="2">$K_{i}$</td><td rowspan="2">Молярная доля пара ($\Delta N_{i}/N_{\Sigma0}$), $i_{n,\mu,i}$</td><td colspan="4">$i_{n,\mu}=0.262$</td></tr><tr><td>Число кипомолей паров $\Delta N_{i}$</td><td>$n_{i}=\frac{\Delta N_{i}}{\Delta N_{\Sigma}+N_{o}}$</td><td>$x_{i}=\frac{n_{i}}{K_{i}}$</td><td>$p_{i}=p\cdot n_{i}$ $p_{i}$, бар</td></tr><tr><td>$H$-Гептан $C_{7}H_{16}$</td><td>1,53</td><td>0,3</td><td rowspan="3">0,0012</td><td>15</td><td>0,018</td><td>0,1515</td><td>0,776</td><td>$3.59\cdot10^{-3}$</td><td>0,2</td><td>0,0359</td></tr><tr><td>$H$-Октан $C_{8}H_{18}$</td><td>1,5</td><td>0,29</td><td>5,8</td><td>0,007</td><td>0,0852</td><td>0,436</td><td>$2.02\cdot10^{-3}$</td><td>0,29</td><td>0,0202</td></tr><tr><td>$H$-Декан $C_{10}H_{22}$</td><td>2,09</td><td>0,41</td><td>1</td><td>0,0012</td><td>0,0255</td><td>0,1306</td><td>$6.05\cdot10^{-4}$</td><td>0,51</td><td>0,0061</td></tr><tr><td>Воздух</td><td>$N_{s}=214,53$</td><td>-</td><td></td><td>-</td><td>-</td><td>-</td><td>-</td><td>0,994</td><td>-</td><td>10</td></tr><tr><td>Топливная смесь</td><td>$N_{\Sigma0}=5,12$</td><td>1,0</td><td></td><td>-</td><td>-</td><td>0,262</td><td>$\Delta N_{\Sigma}=1,343$</td><td>-</td><td>1,0</td><td>-</td></tr><tr><td>Топливо-воздушная смесь</td><td>$N_{s}+N_{\Sigma0}=219,65$</td><td>-</td><td></td><td>-</td><td>-</td><td>-</td><td>$N_{s}+\Delta N_{\Sigma}=215,87$</td><td>1,0002</td><td>-</td><td>10,06</td></tr></table>
```

### boundary-layers — 75%

Missing: Параметры пограничного слоя, Область внутри пограничного слоя, Длина пути перемешивания, Турбулентное число Прандтля

```

<table border="1"><tr><td rowspan="2">Параметры погранчного слоя</td><td colspan="2">Внутренний пристенный слой</td><td rowspan="2">Области логарфимчесского закона(закона стенки)</td><td>Внешний слой</td></tr><tr><td>Вязкий подслой</td><td>Переходный слой</td><td>Закон следа</td></tr><tr><td>Области внутри погранчного слоя(приближению)</td><td>0＜y^{+}＜50＜\frac{y}{\delta}＜0,002</td><td>5＜y^{+}＜600,002＜\frac{y}{\delta}＜0,02</td><td>60＜y^{+}＜3000,002＜\frac{y}{\delta}＜0,1</td><td>300＜y^{+}＜30000,1＜\frac{y}{\delta}＜1</td></tr><tr><td>Распределение скорости</td><td>\frac{\bar{u}}{u_{\tau}}=y^{+}$</td><td>$\frac{\bar{u}}{u_{\tau}}=11\text{ arctg }\frac{y^{+}}{11}(B_{q}=0;k+=0)$</td><td>$\frac{\bar{u}}{u_{\tau}}=\frac{1}{k}\ln y^{+}+C(B_{q},k)^{+}$</td><td>$\frac{u_{e}-u}{u_{\tau}}=2,5\ln\left(\frac{y}{\delta}\right)+\frac{\Pi\left(B_{q}\right)}{k}\left[2-w\left(\frac{y}{\delta}\right)\right]$</td></tr><tr><td>Турбулентная вязкость $v_{t}$</td><td colspan="3">$v_{t}=ku_{\tau}y$</td><td>$v_{t}=\alpha_{1}u_{\tau}\delta0,06\leqslant\alpha_{1}\leqslant0,075$</td></tr><tr><td>Длина пути перемещения $l$</td><td colspan="3">$l=kyD$</td><td>$l\approx0,098$</td></tr><tr><td>Турбулентное число Прандтеля $Pr_{t}(Pr&gt;0,6)$</td><td colspan="3">$0,90<Pr_{t}<1,02$</td><td>$Pr_{t}=0,95-0,45\left(\frac{y}{\delta}\right)^{2}$</td></tr><tr><td>Распределение температуры $\bar{T}$</td><td>$\bar{T}=T_{w}(1-B_{q}Pr_{w}y^{+})$</td><td></td><td>$\bar{T}=T_{w}-\frac{k\dot{q}_{w}}{k\theta c_{p}\tau_{w}}-\frac{k\bar{u}^{2}}{2k\theta c_{p}}$</td><td></td></tr><tr><td>Примечания</td><td colspan="2">Зависит от скорости; не зависит от градиента давления</td><td>Градиент скорости не зависит от $v$</td><td>Зависит от градиента давления через параметр $P$</td></tr><tr><td colspan="5">Примечание. $a_{k}=0,41$(константа Кармана); $k_{0}=0,45$; $B_{q}=\text{см.}(187)$; $k^{+}=\text{см.}(188)$; $D=\text{см.}(204)$; $w(y/\delta)=2\sin^{2}[\pi y/(2\delta)]$; $C(B_{q},k^{+})=5,2+30,7B_{q}+226B^{2}q,0<k^{+}<5$-гидравлический гладкая шероховатость; $C(0,k^{+})=8,5-2,5\ln k^{+},60<k^{+}$-полностью выраженная шероховатость.</td></tr></table>
```

### thermodynamic-values — 83%

Missing: Величина, К, °C

```

<table border="1"><tr><td>Велична</td><td>Обозначение1</td><td>Единицы физических величин</td></tr><tr><td>Энтальпия(удельная)</td><td>h</td><td>Дж/кг</td></tr><tr><td>Внутренняя энергия(удельная)</td><td>u</td><td>Дж/кг</td></tr><tr><td>Функция Гиббса, или свободная энергия(удельная)</td><td>g=h-Ts</td><td>Дж/кг</td></tr><tr><td>Свободная энергия(удельная)</td><td>f=u-Ts</td><td>Дж/кг</td></tr><tr><td>Энергия(удельная)</td><td>s</td><td>Дж/(кг·K)</td></tr><tr><td>Химический потенциал</td><td>μ</td><td>Дж/кг</td></tr><tr><td>Удельная теплоемкость</td><td>cp,cv</td><td>Дж/(кг·K)</td></tr><tr><td>Температура</td><td>T</td><td>K,℃</td></tr><tr><td>Среднелогарифмическая разность температур</td><td>ΔTLM</td><td>K,℃</td></tr></table>
```

### indices — 90%

Missing: Стенка

```

<table border="1"><tr><td>Величина</td><td>Обозначение</td><td>Величина</td><td>Обозначение</td></tr><tr><td>Степка</td><td>w</td><td>Жидкость</td><td>l</td></tr><tr><td>Объем</td><td>b</td><td>Газовая фаза</td><td>g</td></tr><tr><td>Среднее значение</td><td>m</td><td>Вход</td><td>in</td></tr><tr><td>Твердая фаза</td><td>s</td><td>Выход</td><td>out</td></tr></table>
```

### dimensionless-numbers — 84%

Missing: Число Гретха, Число Релея, Число Рейнольдса, Число Стэнтона

```

<table border="1"><tr><td>Наименование</td><td>Обозначение и определение</td></tr><tr><td>Число Архимеда</td><td>Ar=gl3Δρ/(v2ρ)=gl3ρΔρ/η2</td></tr><tr><td>Число Био</td><td>Bi=αgl/λs или αl1/λs</td></tr><tr><td>Эффективность</td><td>E</td></tr><tr><td>Число Эйлера</td><td>Eu=Δp/(ρu2/2)</td></tr><tr><td>Число Фурье</td><td>Fo=kt/l2=λt(ρcpl2)</td></tr><tr><td>Число Фруда</td><td>Fr=u2/gl</td></tr><tr><td>Число Галилея</td><td>Ga=l3g/v2=l3gρ2/η2</td></tr><tr><td>Число Грасгофа</td><td>Gr=gl3Δρ/(v2ρ)=gl3ρΔρ/η2</td></tr><tr><td>Число Гретаца</td><td>Gz=ud2/(kl)=ud2ρcp/(λl)=PePrd/l</td></tr><tr><td>Число Кнудсена</td><td>Kn=l0/l, где l0-длина свободного пробета молекул</td></tr><tr><td>Число Льюиса</td><td>Le=k/δ=λ/(ρcpδ)</td></tr><tr><td>Число Маха</td><td>Ma=u/u3вука</td></tr><tr><td>Число единиц переноса</td><td>NTU</td></tr><tr><td>Число Нуссельта</td><td>Nu=αl/λ</td></tr><tr><td>Число Пекле</td><td>Pe=ul/k=ulρcp/λ=RePr</td></tr><tr><td>Число фазового перехода1</td><td>Ph=cpΔT/Δhgl</td></tr><tr><td>Число Прандтля</td><td>Pr=v/k=ηcp/λ</td></tr><tr><td>Число Реляя</td><td>Ra=CrPr</td></tr><tr><td>Число Рейнольда</td><td>Re=ul/v=ulρ/η=ml/η</td></tr><tr><td>Число Шмидта</td><td>Sc=v/δ=ηρ/δ</td></tr><tr><td>Число Шервуда</td><td>Sh=βl/δ</td></tr><tr><td>Число Стентона</td><td>St=α/(ρucp)=Nu/(RePr)</td></tr><tr><td>Число Струхаля</td><td>Sr=fl/u</td></tr><tr><td>Число Вебера</td><td>We=u2ρl/σ</td></tr></table>
```

### reaction-values — 69%

Missing: Энергия активации, Коэффициент активности, Коэффициент летучести, Стехиометрические коэффициенты

```

<table border="1"><tr><td>Величина</td><td>Обозначение</td><td>Единицы физических величины</td></tr><tr><td>Энтальпия реакции, энтальпия фазового перехода, скрытая теллота</td><td>$\Delta h$</td><td>Дж/кг</td></tr><tr><td>Энергия активизации</td><td>$\Delta E$</td><td>Дж/кг</td></tr><tr><td>Константа равновесия</td><td>$K$</td><td>Различные</td></tr><tr><td>Константа скорости реакции</td><td>$k$</td><td>Различные</td></tr><tr><td>Скорость реакции</td><td>$r$</td><td>моль/(M3·c)</td></tr><tr><td>Козффициент активности</td><td>$\gamma_{i}$</td><td>—</td></tr><tr><td>Козффициент летучести</td><td>$\gamma_{g}$</td><td>—</td></tr><tr><td>Стехнометрические коэффициенты</td><td>$\nu_{i}$</td><td>—</td></tr></table>
```

### physical-constants — 73%

Missing: Величина, Больцмана, Ускорение силы тяжести, Стандартное ускорение силы тяжести

```

<table border="1"><tr><td>Велична</td><td>Обозначение</td><td>Единицы физических величины</td></tr><tr><td>Универсальная газовая постоянная</td><td>$\bar{R}$</td><td>8,314 Дж/(моль·К)</td></tr><tr><td>Число Лошмидта</td><td>$\bar{L}$</td><td>2,6872·1019cm-3</td></tr><tr><td>Число Авогадро</td><td>$\bar{L}$</td><td>6,0252·10231/mоль</td></tr><tr><td>Постоянная Стефана-Больцманa</td><td>$C_{s}$</td><td>5,6697·10-8Bt/(m2·K4)</td></tr><tr><td>Ускорение силы тяжестни</td><td>$g$</td><td>m/c2</td></tr><tr><td>Стандартое ускорение силы тяжестни</td><td>$g_{n}$</td><td>9,8m/c2</td></tr></table>
```

## The artifact that was measured

The row "MinerU2.5-Pro, Q8_0 (the project's own conversion)" of the table
stand's result is the project's own conversion of the vendor's weights,
published under the project's control (ADR 364). The other artifact is the
community's own packaging of the same weights.

**the project's own conversion** — the repository `gladskikh/MinerU2.5-Pro-2605-1.2B-GGUF`,
converted from `opendatalab/MinerU2.5-Pro-2605-1.2B` (Apache-2.0) with
llama.cpp b8100.
The source revision: `08aaea840498d49ce16247b6263196cf02814885`.

| file | size (bytes) | sha256 |
| --- | --- | --- |
| `MinerU2.5-Pro-2605-1.2B.Q8_0.gguf` | 531066400 | `7839bb20f324cae760969badfc493f9384751aa62aa664877556f6da1b095b3a` |
| `MinerU2.5-Pro-2605-1.2B.mmproj-Q8_0.gguf` | 709409504 | `2b339d1483bc6ca8f097e7a2b1f9042aeeb2ceea7db01a94c10e77316e538e8e` |

**the community packaging** — the repository `mradermacher/MinerU2.5-Pro-2605-1.2B-GGUF`,
converted from `opendatalab/MinerU2.5-Pro-2605-1.2B` (Apache-2.0) with
llama.cpp, the community's own conversion and quantization.

| file | size (bytes) | sha256 |
| --- | --- | --- |
| `MinerU2.5-Pro-2605-1.2B.Q8_0.gguf` | 531066976 | `f4718f8db27028b2d45ae14c46c56adf180b5df5a675fa1af7ac759ebfe4b09a` |
| `MinerU2.5-Pro-2605-1.2B.mmproj-Q8_0.gguf` | 709409600 | `b6c08ab50352677f7396af45ee60682f353f55488e26911d8154bfc37514d3f8` |

### The comparison with the community packaging

The two artifacts hold **the same weights**: every one of the tensors of
the model and of the projector is byte-identical to the community
packaging's. The answers follow the weights — the table replies are
byte-identical on every crop, and the layout pass gives the same block
count on every corpus page (and the same bytes).

The comparison is reproducible from the repository:

    python3 OCRtest/tables/compare-gguf.py \
        /Users/gladskikh/Documents/GitHub/GladOCR/tmp/convert-mineru/out/MinerU2.5-Pro-2605-1.2B.Q8_0.gguf \
        /Users/gladskikh/Library/Application Support/GladOCR/GladOCR/models/mradermacher__MinerU2.5-Pro-2605-1.2B-GGUF/MinerU2.5-Pro-2605-1.2B.Q8_0.gguf

    python3 OCRtest/tables/compare-gguf.py \
        /Users/gladskikh/Documents/GitHub/GladOCR/tmp/convert-mineru/out/MinerU2.5-Pro-2605-1.2B.mmproj-Q8_0.gguf \
        /Users/gladskikh/Library/Application Support/GladOCR/GladOCR/models/mradermacher__MinerU2.5-Pro-2605-1.2B-GGUF/MinerU2.5-Pro-2605-1.2B.mmproj-Q8_0.gguf

    tensors: 290 vs 290; common: 290
    identical tensors: 290 of 290
    bytes compared: 525120000
    SAME WEIGHTS

    tensors: 520 vs 520; common: 520
    identical tensors: 520 of 520
    bytes compared: 709379584
    SAME WEIGHTS

The table replies of the two artifacts are byte-identical on 8 of
the 8 crops.

### The layout pass over the orientation corpus

The block counts of the ten pages: the app's markup pass — the page squashed
to 1036×1036 (`src/app/LayoutController.cpp`), the layout role's system
message and request parameters (`docs/13-model-mineru.md` §4), the server
started with `--special`, the blocks counted the way `MinerULayoutParser`
counts them. The stand is `layout-blocks.py`.

| page | the project's own conversion | the community packaging |
| --- | --- | --- |
| `0_0_eq_easy.png` | 6 | 6 |
| `1_1_text_2_columns.png` | 21 | 21 |
| `2_2_eq_hard.png` | 18 | 18 |
| `3_3_eq_medium.png` | 16 | 16 |
| `4_4_eq_hard2.png` | 51 | 51 |
| `5_5_eq_insane.png` | 40 | 40 |
| `6_6_eq_table_easy.png` | 8 | 8 |
| `7_7_eq_table_hard.png` | 3 | 3 |
| `8_8_eq_table_insane.png` | 17 | 17 |
| `9_9_tables.png` | 15 | 15 |

The stand's page is Pillow's LANCZOS resize to the same 1036×1036 square;
the app's is Qt's smooth resize (`src/app/LayoutController.cpp:103`). The two
resamplings give different pixels, so the numbers above are the stand's
approximation of the app's markup. The comparison of the two artifacts is
unaffected: their replies are byte-identical, so any counting rule gives the
same numbers for both.

### The table's numbers and ADR 360

The table's scores are one session's numbers: the stand ran over the four
models (the report's five rows: MinerU in two packagings) in one session on
this machine, over the replies cached in `work/cache/`. ADR 360 and ADR 361
record them — 95 % for PaddleOCR-VL-1.8, 94 % for MinerU, 88 % for Granite
Vision 5.0 and 79 % for GLM-OCR. The earlier session's figures (91 % / 90 % /
85 % / 78 %) and Granite Vision's timing comparison belong to that earlier
session — ADR 361 attributes the timings to it.
